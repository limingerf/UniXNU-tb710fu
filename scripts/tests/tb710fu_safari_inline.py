#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Play a short, clear MP4 in Safari and check the board's AVD counters.

Requires Python 3.13 on the logged-in tablet. Use a moving, single-track
fixture with a known frame count. Stop other video playback first.
"""
import argparse
import http.server
import json
import queue
import re
import secrets
import subprocess
import threading
import time
from pathlib import Path

PAGE = b"""<!doctype html><meta charset=utf-8><title>TB710FU Safari test</title>
<style>body{background:#14232c;color:white;font:18px system-ui}
video{max-height:75vh;max-width:95vw}</style>
<video muted playsinline controls></video><p>Waiting for frames...</p>
<script>
const v=document.querySelector('video'), label=document.querySelector('p');
const flags=new URLSearchParams(location.hash.slice(1)), frames=new Set();
const sample=!flags.has('timing');
let ctx;
if(sample){
  const c=document.createElement('canvas');c.width=24;c.height=16;
  ctx=c.getContext('2d',{willReadFrequently:true});
}
let n=0, seen=0, done=false, visible=true;
const gaps=[], pauses=[], timerPauses=[];
if(flags.has('heartbeat')){
  let lastTick=performance.now();
  const timer=setInterval(()=>{
    if(done){clearInterval(timer);return;}
    const now=performance.now();
    if(now-lastTick>25 && timerPauses.length<32)timerPauses.push([Date.now(),now-lastTick]);
    lastTick=now;
  },8);
}
let last, distance=0;
if(flags.has('scroll')){
  v.style.cssText='position:fixed;top:0;left:0';
  for(let i=0;i<250;i++){
    const row=document.createElement('div');
    row.textContent='Video and scroll test '+i;
    row.style.cssText='background:#274451;padding:16px;margin:10px';
    document.body.appendChild(row);
  }
  function scroll(t){
    if(done)return;
    if(last!==undefined)gaps.push(t-last);
    if(t-last>25 && pauses.length<32) pauses.push([Math.round(v.currentTime*1000),t-last,scrollY,Date.now()]);
    last=t;
    distance=Math.max(distance,scrollY);
    scrollTo(0,7*(240-Math.abs(gaps.length%480-240)));
    requestAnimationFrame(scroll);
  }
  v.addEventListener('playing',()=>requestAnimationFrame(scroll),{once:true});
}
function finish(reason) {
  if(done)return;
  done=true;
  const q=v.getVideoPlaybackQuality();
  const report={reason,visible,n,seen,images:sample?frames.size:null,time:v.currentTime,
    width:v.videoWidth,height:v.videoHeight,dropped:q.droppedVideoFrames,total:q.totalVideoFrames};
  if(gaps.length){
    gaps.sort((a,b)=>a-b);
    report.scroll={until:Date.now(),pauses,distance,samples:gaps.length,p95:gaps[Math.floor(gaps.length*.95)],
      max:gaps.at(-1),over25:gaps.filter(t=>t>25).length};
    if(flags.has('heartbeat'))report.scroll.timerPauses=timerPauses;
    scrollTo(0,0);
  }
  label.textContent=JSON.stringify(report);
  // A second load() after clearing src reopened the decoder for one
  // picture on 26C5035r. Do not initiate another resource selection.
  v.pause(); v.removeAttribute('src');
  fetch('result',{method:'POST',body:JSON.stringify(report)});
}
function tick(t,m){
  if(done)return;
  visible=visible && !document.hidden;
  n=m.presentedFrames;
  if((seen++ % 10)===0 && sample){
    try {
      ctx.drawImage(v,0,0,24,16);
      const pixels=ctx.getImageData(0,0,24,16).data;
      let key=0;
      for(let i=0;i<pixels.length;i+=4)key=((key*31)+pixels[i])|0;
      frames.add(key);
    } catch(e){finish('canvas error');return;}
  }
  v.requestVideoFrameCallback(tick);
}
v.requestVideoFrameCallback(tick);
v.onerror=()=>finish('video error');
v.onended=()=>finish('ended');
v.muted=true;v.src='clip.mp4';
setTimeout(()=>finish('timeout'),25000);
v.play().catch(()=>finish('play failed'));
</script>"""


def counters():
    status = subprocess.check_output(['/usr/sbin/sysctl', '-n', 'hw.tb710fu_iris33_status'], text=True)
    result = {}
    for section, keys in [('avd', ('creates', 'in', 'delivered', 'err')),
                          ('vtpv', ('open', 'close', 'pic', 'ioc_err')), ('video', ('fault',))]:
        line, = [s for s in status.splitlines() if 'iris33-' + section + ':' in s]
        for key in keys:
            if key == 'ioc_err' and ' ioc_errors=' in line:
                key = 'ioc_errors'
            result[key] = int(re.search(r'\b' + key + r'=(0[xX][0-9a-fA-F]+|\d+)\b', line)[1], 0)
    return result


def close_test_tab(url):
    # Only the loopback URL carrying this run's random token is ours.
    script = """
    on run argv
        set targetURL to item 1 of argv
        tell application "Safari"
            repeat with w in windows
                repeat with t in tabs of w
                    if URL of t is targetURL then
                        close t
                        return
                    end if
                end repeat
            end repeat
        end tell
        error "Test tab not found"
    end run
    """
    subprocess.run(['/usr/bin/osascript', '-', url], input=script, text=True, check=True, timeout=10)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('clip', type=Path)
    parser.add_argument('frames', type=int, help='expected number of coded pictures')
    parser.add_argument('--scroll', action='store_true', help='scroll behind the visible inline video')
    parser.add_argument('--heartbeat', action='store_true', help='sample JS timer gaps alongside scroll callbacks')
    parser.add_argument('--close-tab', action='store_true', help='include tab closure via Safari Automation in counters')
    parser.add_argument('--hide-ms', type=int, help='test WebKit control fade timing on the fixture only')
    parser.add_argument('--timing-only', action='store_true',
                        help='disable canvas readbacks for timing, without verifying pixel changes')
    args = parser.parse_args()
    if args.hide_ms is not None and not 1 <= args.hide_ms <= 60000:
        parser.error('hide delay must be between 1 and 60000 ms')
    if not args.clip.is_file() or args.frames <= 0:
        parser.error('provide a local MP4 and a positive frame count')
    page = PAGE
    if args.hide_ms is not None:
        # WebKit reads this attribute during media control initialization.
        page = page.replace(b'<video ', f'<video data-auto-hide-delay="{args.hide_ms}" '.encode(), 1)
    length = args.clip.stat().st_size
    route = '/' + secrets.token_hex(16) + '/'
    results = queue.Queue(maxsize=1)

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *unused):
            pass

        def do_GET(self):
            if self.path == route:
                self.send_response(200)
                self.send_header('Content-Type', 'text/html; charset=utf-8')
                self.end_headers()
                self.wfile.write(page)
                return
            if self.path != route + 'clip.mp4':
                return self.send_error(404)
            partial = self.headers.get('Range')
            match = re.fullmatch(r'bytes=(\d+)-(\d*)', partial or '')
            if partial and not match:
                return self.send_error(416)
            start = int(match[1]) if match else 0
            end = min(length-1, int(match[2])) if match and match[2] else length-1
            if start > end:
                return self.send_error(416)
            self.send_response(206 if partial else 200)
            self.send_header('Accept-Ranges', 'bytes')
            self.send_header('Content-Type', 'video/mp4')
            self.send_header('Content-Length', str(end-start+1))
            if partial:
                self.send_header('Content-Range', f'bytes {start}-{end}/{length}')
            self.end_headers()
            try:
                with args.clip.open('rb') as f:
                    f.seek(start)
                    while start <= end:
                        chunk = f.read(min(65536, end-start+1))
                        if not chunk:
                            break
                        self.wfile.write(chunk)
                        start += len(chunk)
            except (ConnectionResetError, BrokenPipeError):
                pass

        def do_POST(self):
            if self.path != route + 'result':
                return self.send_error(404)
            try:
                size = int(self.headers.get('Content-Length', '0'))
                if not 0 < size <= 4096:
                    return self.send_error(400)
                results.put_nowait(json.loads(self.rfile.read(size)))
            except (ValueError, queue.Full):
                return self.send_error(400)
            self.send_response(204)
            self.end_headers()

    before = counters()
    with http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler) as server:
        thread = threading.Thread(target=server.serve_forever, daemon=True)
        thread.start()
        try:
            url = f'http://127.0.0.1:{server.server_port}{route}'
            flags = [key for key, active in [('scroll', args.scroll), ('timing', args.timing_only)] if active]
            if args.heartbeat:
                flags.append('heartbeat')
            if flags:
                url += '#' + '&'.join(flags)
            subprocess.run(['/usr/bin/open', '-a', 'Safari', url], check=True, timeout=10)
            report = results.get(timeout=40)
        except queue.Empty:
            report = {'reason': 'no report'}
        finally:
            server.shutdown()
            thread.join()
    time.sleep(2)
    if args.close_tab:
        close_test_tab(url)
        time.sleep(3)
    after = counters()
    delta = {k: after[k] - v for k, v in before.items()}
    # A single clip must account for exactly one decoder session.
    # Counters are system-wide. Keep any excess work visible in the report.
    extra = delta['delivered'] - args.frames
    complete = delta['creates'] == 1 and extra == 0
    ok = (report.get('reason') == 'ended' and report.get('visible') and
          (not args.scroll or report.get('scroll', {}).get('distance', 0) > 0) and
          (args.timing_only or (report.get('images') or 0) > 1) and report.get('n', 0) > 1 and
          complete and delta['open'] == delta['close'] == delta['creates'] and
          not delta['err'] and not delta.get('ioc_errors', delta.get('ioc_err')) and not after['fault'] and
          delta['in'] == delta['delivered'] == delta['pic'])
    print(json.dumps(dict(page=report, delta=delta, expected=args.frames, timing_only=args.timing_only,
                          close_tab=args.close_tab, hide_ms=args.hide_ms,
                          picture_difference=extra, passed=bool(ok))))
    return 0 if ok else 1


if __name__ == '__main__':
    raise SystemExit(main())
