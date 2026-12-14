"""Headless disk cache integration test. Never contacts Spotify."""
import os, subprocess, tempfile, time
from pathlib import Path

root=Path(__file__).resolve().parent
with tempfile.TemporaryDirectory() as work:
    d=Path(work)
    env=dict(os.environ,SDL_VIDEODRIVER='dummy',RG_FONT=str(root.parent/'res/fonts/lato.ttf'),
             PATH=work+':'+os.environ['PATH'])
    (d/'library-auth.json').write_text('{}')
    media=d/'media'
    media.mkdir()
    (d/'cache-store').symlink_to(media,target_is_directory=True)
    (d/'library.py').write_text("""import json
open('calls','a').write('p')
print(json.dumps({'rows':[{'title':'Example','cover':'https://i.scdn.co/image/example'}]}))
""")
    curl=d/'curl'
    curl.write_text('#!/bin/sh\nprintf a >>calls\ncat demo.png\n')
    curl.chmod(0o700)
    (d/'demo.png').write_bytes((root/'brand.png').read_bytes())
    def run(hits):
        out=subprocess.check_output([root/'now','--check-art'],cwd=d,env=env,text=True,timeout=25)
        assert hits in out and 'rows=1 covers=1 decoded=1' in out,out
    run('list_hits=0 art_hits=0')
    cache=media/'cache-v1'
    assert (cache.stat().st_mode & 0o777)==0o700
    assert all((p.stat().st_mode & 0o777)==0o600 for p in cache.iterdir())
    helper=d/'library.py'
    helper.rename(d/'disabled')
    curl.write_text('#!/bin/sh\nexit 1\n')
    run('list_hits=1 art_hits=1')
    meta=next(cache.glob('p*'))
    def age(seconds):
        t=time.time()-seconds
        os.utime(meta,(t,t))
    helper.write_text("print('{\"error\":\"offline\"}')")
    age(400)
    run('list_hits=1 art_hits=1')
    (d/'disabled').replace(helper)
    run('list_hits=1 art_hits=1')
    assert (d/'calls').read_text()=='pap'
    meta.write_bytes(b'bad'*32)
    run('list_hits=0 art_hits=1')
    age(86401)
    run('list_hits=0 art_hits=1')
    assert (d/'calls').read_text()=='pappp'
    for i in range(36):
        with (cache/('a'+format(i,'064x'))).open('wb') as f:
            f.truncate(2097152)
    curl.write_text('#!/bin/sh\ncat demo.png\n')
    subprocess.run([root/'now','--check-art'],cwd=d,env=env,check=True,timeout=25)
    assert sum(f.stat().st_size for f in cache.iterdir())<=64*1024**2
    print('Disk cache integration passed')
