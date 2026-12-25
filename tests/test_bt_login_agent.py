"""Exercise the actual embedded LaunchAgent with a model of the JXA bridge."""

import ast
import pathlib
import plistlib
import shlex
import shutil
import subprocess
import unittest


class BluetoothLoginAgent(unittest.TestCase):
    def test_login_reconnect(self):
        source = (pathlib.Path(__file__).resolve().parents[1] /
                  "package/BootWatchdogPolicy.c").read_text()
        literal = source.split("static const char bt_power_agent_plist[] =", 1)[1]
        xml = ast.literal_eval("(" + literal.split(";\n\n", 1)[0] + ")")
        job = plistlib.loads(xml.encode())
        self.assertTrue(job["RunAtLoad"])
        self.assertNotIn("system_profiler", xml)
        self.assertNotIn("screenIsLocked", xml)
        shell, flag, script = job["ProgramArguments"]
        self.assertEqual((shell, flag), ("/bin/sh", "-c"))
        if sh := shutil.which("sh"):
            subprocess.run([sh, "-n", "-c", script], check=True)
            mock = script.replace("/dev/cu.BLTH", "/dev/null").replace("/usr/bin/osascript", "echo")
            for uid in (0, 501):
                cmd = mock.replace("/usr/bin/id -u", f"echo {uid}")
                output = subprocess.check_output([sh, "-c", cmd], text=True)
                self.assertIn("IOBluetoothPreferenceSetControllerPowerState(1)", output)
                self.assertEqual("pairedDevices" in output, uid != 0)
        args = shlex.split(script.split("exec /usr/bin/osascript ", 1)[1])
        self.assertEqual(args[:-1], ["-l", "JavaScript", "-e"])
        node = shutil.which("node") or shutil.which("node.exe")
        self.assertIsNotNone(node, "Node.js is required for the JXA model")
        subprocess.run([node, "-e", MODEL], input=args[-1], text=True, check=True)


MODEL = r"""
const assert = require('node:assert/strict');
const script = new (require('node:vm').Script)(require('node:fs').readFileSync(0, 'utf8'));
function run(frames, expectedCalls, expectedWaits) {
    const calls = [];
    const waits = [];
    let pass = -1;
    const $ = () => null;
    $.IOBluetoothHostController = {get defaultController() {
        return {powerState: frames[pass] === 'off' ? 0 : 1};
    }};
    $.IOBluetoothDevice = {get pairedDevices() {
        const list = frames[pass];
        assert.notEqual(list, 'off');
        return list && {count: list.length, objectAtIndex: i => list[i]};
    }};
    function device(addressString, classOfDevice, overrides = {}) {
        return {addressString, classOfDevice, isPaired: true, isConnected: false,
            openConnectionWithPageTimeoutAuthenticationRequired(target, timeout, auth) {
                assert.equal(target, null);
                assert.equal(auth, true);
                assert.equal(timeout, 0x0800);
                calls.push([pass, addressString]);
                if (this.connectOnOpen) this.isConnected = true;
                return this.error || 0;
            }, ...overrides};
    }
    frames = frames.map(f => Array.isArray(f) ? f.map(d => device(...d)) : f);
    let pending = null, methods;
    $.NSTimer = {scheduledTimerWithTimeIntervalTargetSelectorUserInfoRepeats(sec, agent, selector, info, repeats) {
        assert.equal(pending, null);
        assert.equal(repeats, false);
        waits.push(sec);
        pending = methods[selector].implementation;
        return {get invalidate() { pending = null; }};
    }};
    $.NSPort = {};
    $.NSRunLoop = {currentRunLoop: {addPortForMode() {}, get run() {
        for (pass = 0; pass < frames.length; pass++) {
            if (!pending) methods['onWake:'].implementation();
            const callback = pending;
            pending = null;
            callback();
        }
    }}};
    script.runInNewContext({$, ObjC: {import() {}, unwrap: x => x,
        registerSubclass(spec) {
            methods = spec.methods;
            $[spec.name] = {alloc: {init: {}}};
        }}}, {timeout: 1000});
    assert.deepEqual(calls, expectedCalls);
    if (expectedWaits) assert.deepEqual(waits, expectedWaits);
}
const kb = ['keyboard', 0x2540], mouse = ['mouse', 0x0580], combo = ['combo', 0x05c0];
const kbConn = [...kb, {isConnected: true}], failed = [...kb, {error: 1}], removed = [...kb, {isPaired: false}];
run(['off', [kbConn], [kb]], [[2, 'keyboard']], [2, 5, 2, 5]);
run([[], [mouse, combo], [mouse, combo]], [[1, 'mouse'], [2, 'combo']]);
run([[kbConn]], [], [2]);
run([[kbConn], [kb], [kbConn]], [[1, 'keyboard']], [2, 2, 5]);
run([[failed], 'off', [kb]], [[0, 'keyboard'], [2, 'keyboard']], [2, 5, 10, 20]);
run([[removed, ['audio', 0x0440], ['gamepad', 0x0508], ['unknown', 0]]],
    [], [2]);
run([[failed, mouse], [failed, mouse], [failed, mouse]], [[0,'keyboard'], [1,'mouse'], [2,'keyboard']]);
run([[[...kb, {connectOnOpen:true}]]], [[0, 'keyboard']], [2]);
run(Array(7).fill([failed]), Array.from({length: 7}, (_, i) => [i, 'keyboard']),
    [2, 5, 10, 20, 40, 80, 300, 300]);
"""


if __name__ == "__main__":
    unittest.main()
