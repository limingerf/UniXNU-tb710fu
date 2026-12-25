#!/usr/bin/env python3
"""Inspect decoder eligibility on the TB710FU macOS 26C5035r image.

Run as the logged-in user. Listing decoders initializes VideoToolbox in
this process and may increment transport open counters. No media is played.
A successful preflight does not establish that another process can decode.
"""
import ctypes as ct
import json
import plistlib
import signal
import os
import tempfile
from pathlib import Path


def read(*command):
    # The tablet Python runtime returns (0, 0) for os.pipe(). Use a
    # private temporary file and posix_spawn without a shell or pipe.
    with tempfile.TemporaryFile() as output:
        actions = [(os.POSIX_SPAWN_DUP2, output.fileno(), 1)]
        pid = os.posix_spawn(command[0], command, os.environ, file_actions=actions)
        if os.waitpid(pid, 0)[1]:
            raise RuntimeError(f'command failed: {command[0]}')
        output.seek(0)
        return output.read()


def decoder_list():
    # The private enumeration ABI is specific to this system build.
    ptr = ct.c_void_p
    cf = ct.CDLL('/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation')
    vt = ct.CDLL('/System/Library/Frameworks/VideoToolbox.framework/VideoToolbox')

    def api(lib, name, result, *args):
        f = getattr(lib, name)
        f.argtypes = args
        f.restype = result
        return f

    copy = api(vt, 'VTCopyVideoDecoderList', ct.c_int32, ptr, ct.POINTER(ptr))
    serialize = api(cf, 'CFPropertyListCreateData', ptr, ptr, ptr, ct.c_long, ct.c_long, ptr)
    length = api(cf, 'CFDataGetLength', ct.c_long, ptr)
    address = api(cf, 'CFDataGetBytePtr', ptr, ptr)
    release = api(cf, 'CFRelease', None, ptr)
    array = ptr()
    status = copy(None, ct.byref(array))
    if status or not array:
        raise RuntimeError(f'decoder enumeration failed ({status})')
    try:
        data = serialize(None, array, 200, 0, None)
        if not data:
            raise RuntimeError('decoder list is not a property list')
        try:
            entries = plistlib.loads(ct.string_at(address(data), length(data)))
        finally:
            release(data)
    finally:
        release(array)
    # 26C5035r expands a hardware decoder into one entry per render ID.
    # A successful global IORegistry key lookup alone is insufficient.
    render = api(vt, 'VTCopyRenderIDArrayForIORegistryKey', ct.c_int32, ptr, ct.POINTER(ptr))
    string = api(cf, 'CFStringCreateWithCString', ptr, ptr, ct.c_char_p, ct.c_uint32)
    count = api(cf, 'CFArrayGetCount', ct.c_long, ptr)
    renders = {}
    for name in ('IOAVDHEVCDecodeCapabilities', 'IOAVDH264DecodeCapabilities'):
        key = string(None, name.encode('ascii'), 0x08000100)
        ids = ptr()
        try:
            if not key or render(key, ct.byref(ids)):
                raise RuntimeError(f'render query failed for {name}')
            renders[name] = count(ids) if ids else 0
        finally:
            if ids:
                release(ids)
            if key:
                release(key)
    return entries, renders


def inspect(components, entries, present):
    ids = {item.get('DecoderID') for item in entries if item.get('IsHardwareAccelerated')}
    provider = present('-c', 'AppleAVD')
    report = {'scope': 'local process only', 'AppleAVD': provider, 'decoder_count': len(entries)}
    for family in ('avc', 'hevc'):
        name = 'com.apple.videotoolbox.videodecoder.avd.' + family
        component, = [c for c in components if c['CMClassImplementationID'] == name]
        keys = {component['CMDependencies']['IORegistryRequiredKey'],
                component['CMMatchingInfo']['VTIORegistryCapabilitiesKey']}
        values = {k: present('-k', k) for k in sorted(keys)}
        report[family] = {
            'properties': values, 'avd_registered': name in ids,
            'iris_pv_registered': 'paravirtualized:com.unixnu.videodecoder.iris.' + family in ids,
            'avd_prerequisites_present': provider and all(values.values()) and name in ids,
        }
    return report


def pv_clients():
    raw = read('/usr/sbin/ioreg', '-l', '-a', '-r', '-c',
               'AppleVideoToolboxParavirtualizationDriver')
    counts = {'decoder_xpc': 0, 'webkit_gpu': 0, 'webkit_unspecified': 0}
    for service in plistlib.loads(raw) if raw.strip() else []:
        for child in service.get('IORegistryEntryChildren', ()):
            creator = child.get('IOUserClientCreator', '').partition(', ')[2]
            # Darwin may truncate process names to 16 characters.
            if creator.startswith('VTDecoderXPCServ'):
                counts['decoder_xpc'] += 1
            elif creator.startswith('com.apple.WebKit.GPU'):
                counts['webkit_gpu'] += 1
            elif creator == 'com.apple.WebKit':
                counts['webkit_unspecified'] += 1
    return counts


def iris_provider():
    raw = read('/usr/sbin/ioreg', '-a', '-l', '-r', '-c', 'Tb710fuIrisAVD', '-d', '1')
    if not raw.strip():
        return None
    device, = plistlib.loads(raw)
    report = {k: device.get(k) for k in ('IrisBackend', 'IrisParserABI', 'IOUserClientClass',
                                        'AVCSupported', 'HEVCSupported')}
    for key in ('IOAVDH264DecodeCapabilities', 'IOAVDHEVCDecodeCapabilities'):
        caps = device.get(key, {})
        details = caps.get('VTPerProfileDetails', {})
        report[key] = {str(p): details.get(str(p), {}).get('VTMaxDecodeLevel')
                       for p in caps.get('VTSupportedProfileArray', [])}
    return report


def main():
    signal.alarm(30)
    build = read('/usr/bin/sw_vers', '-buildVersion').decode().strip()
    if build != '26C5035r':
        raise SystemExit(f'unverified VideoToolbox build {build}')
    plugin = Path('/System/Library/Video/Plug-Ins/AppleVideoDecoder.bundle/Contents/Info.plist')
    components = plistlib.loads(plugin.read_bytes())['CMClassImplementations']

    def present(option, key):
        raw = read('/usr/sbin/ioreg', '-a', '-r', option, key, '-d', '1')
        return bool(raw.strip() and plistlib.loads(raw))

    signal.alarm(15)
    entries, renders = decoder_list()
    report = inspect(components, entries, present)
    report['render_device_counts'] = renders
    for codec in ('avc', 'hevc'):
        if not all(renders[key] for key in report[codec]['properties']):
            report[codec]['avd_prerequisites_present'] = False
    report['pv_clients_by_reported_name'] = pv_clients()
    report['iris_provider'] = iris_provider()
    signal.alarm(0)
    report['build'] = build
    print(json.dumps(report, indent=2))
    return 0 if all(report[c]['avd_prerequisites_present'] for c in ('avc', 'hevc')) else 2


if __name__ == '__main__':
    raise SystemExit(main())
