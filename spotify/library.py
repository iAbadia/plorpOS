#!/usr/bin/env python3
"""Read-only Spotify library. Only explicit selections reach the local player."""
import base64, hashlib, hmac, json, os, re, secrets, subprocess, sys, time
from http.server import BaseHTTPRequestHandler, HTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlencode, urlsplit
from urllib.request import Request, build_opener, HTTPRedirectHandler
from urllib.error import HTTPError

AUTH = Path('library-auth.json')
REDIRECT = 'http://127.0.0.1:8888/callback'
SCOPES = 'playlist-read-private playlist-read-collaborative user-library-read'
URI = re.compile(r'spotify:(track|episode|playlist|album):([a-zA-Z0-9]{22})')
SIZE = 6

class Failure(Exception):
    pass

class NoRedirect(HTTPRedirectHandler):
    def redirect_request(self, *args):
        return None

def request(url, fields=None, bearer=None):
    req = Request(url, urlencode(fields).encode() if fields else None)
    if bearer:
        req.add_header('Authorization', 'Bearer ' + bearer)
    with build_opener(NoRedirect).open(req, timeout=8) as response:
        return json.loads(response.read(3_000_000))

def clear_cache():
    import shutil
    for root in (AUTH.parent,AUTH.parent/'cache-store'):
        cache=root/'cache-v1'
        if cache.exists():
            shutil.rmtree(cache)

def exchange(client, **params):
    result = request('https://accounts.spotify.com/api/token', dict(client_id=client, **params))
    auth = dict(client=client, access=result['access_token'],
                refresh=result.get('refresh_token') or params.get('refresh_token'),
                expires=time.time()+int(result['expires_in'])-90)
    if not auth['refresh']:
        raise Failure('Sign in again')
    tmp = AUTH.with_suffix('.tmp')
    tmp.write_text(json.dumps(auth))
    os.chmod(tmp, 0o600)
    if params.get('grant_type')=='authorization_code':
        clear_cache()
    tmp.replace(AUTH)
    return auth

def authorize(client):
    if not re.fullmatch('[a-zA-Z0-9]{32}',client):
        raise Failure('Check the Client ID')
    state = secrets.token_urlsafe(32)
    verifier = secrets.token_urlsafe(64)
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).decode().rstrip('=')
    class Callback(BaseHTTPRequestHandler):
        def log_message(self,*args): pass
        def do_GET(self):
            u = urlsplit(self.path)
            q = parse_qs(u.query)
            if (u.path != '/callback' or self.headers.get('Host')!='127.0.0.1:8888'
                or not hmac.compare_digest(q.get('state',[''])[0].encode(),state.encode())):
                self.send_error(400)
                return
            self.server.finished = True
            try:
                exchange(client, grant_type='authorization_code', code=q['code'][0],
                         redirect_uri=REDIRECT,code_verifier=verifier)
                self.server.ok = True
            except Exception:
                self.server.ok = False
            self.send_response(200)
            self.send_header('Cache-Control','no-store')
            self.send_header('Referrer-Policy','no-referrer')
            self.end_headers()
            self.wfile.write(b'Library linked. Return to your Rotate.' if self.server.ok else b'Not linked. Retry setup.')
    with HTTPServer(('127.0.0.1',8888),Callback) as server:
        server.timeout=1
        server.finished=server.ok=False
        print('https://accounts.spotify.com/authorize?'+urlencode(dict(client_id=client,
            response_type='code',redirect_uri=REDIRECT,scope=SCOPES,state=state,
            code_challenge_method='S256',code_challenge=challenge)),flush=True)
        end=time.monotonic()+420
        while not server.finished and time.monotonic()<end:
            server.handle_request()
        if not server.ok:
            raise Failure('Sign-in expired or cancelled')
        print('Linked')

def api(path):
    if not AUTH.exists():
        raise Failure('Link your account on the computer')
    auth=json.loads(AUTH.read_text())
    for attempt in range(2):
        if attempt or time.time()>=auth['expires']:
            auth=exchange(auth['client'],grant_type='refresh_token',refresh_token=auth['refresh'])
        try:
            return request('https://api.spotify.com/v1/'+path,bearer=auth['access'])
        except HTTPError as err:
            if err.code!=401 or attempt: raise

def clean(s):
    return ' '.join((s or '').split())[:240]

def artwork(obj):
    images=obj.get('images') or (obj.get('album') or {}).get('images') or []
    def rank(image):
        w=image.get('width') or 0
        return (0,w) if w>=120 else (1,-w)
    for image in sorted(filter(None,images),key=rank):
        url=image.get('url') or ''
        if len(url)<1024 and url.isascii() and re.fullmatch(
                r'https://[a-z0-9.-]+\.(?:scdn\.co|spotifycdn\.com)/[^\\\s{}\[\]]+',url):
            return url
    return ''

def page(kind,offset,size=SIZE):
    paths={'Playlists':'me/playlists','Liked Songs':'me/tracks','Saved Albums':'me/albums'}
    if kind in paths:
        path=paths[kind]
    else:
        m=URI.fullmatch(kind)
        if not m or m[1] not in ('album','playlist'): raise Failure('Unknown collection')
        path=('albums/'+m[2]+'/tracks' if m[1]=='album' else 'playlists/'+m[2]+'/items')
    if not 0<=offset<=100000: raise Failure('End of library')
    data=api(path+'?'+urlencode(dict(limit=size,offset=offset)))
    # Spotify can filter out an entire page while still offering more.
    # Keep the original page number so Back returns to the right selection.
    for _ in range(3):
        if data['items'] or not data.get('next'): break
        next_offset=int(parse_qs(urlsplit(data['next']).query).get('offset',[offset+size])[0])
        if not offset < next_offset <= 100000: break
        offset=next_offset
        data=api(path+'?'+urlencode(dict(limit=size,offset=offset)))
    rows=[]
    for row in data['items'][:size]:
        row=row or {}
        if kind=='Saved Albums': obj=row.get('album')
        elif kind=='Liked Songs' or path.startswith('playlists/'): obj=row.get('item') or row.get('track')
        else: obj=row
        obj=obj or {}
        uri=obj.get('uri') or ''
        if not URI.fullmatch(uri) or obj.get('is_local') or obj.get('is_playable') is False or obj.get('restrictions'):
            uri=''
        by=', '.join(clean(a.get('name')) for a in obj.get('artists') or [] if a)
        if not by: by=clean((obj.get('owner') or {}).get('display_name'))
        if kind=='Playlists':
            count=(obj.get('items') or obj.get('tracks') or {}).get('total')
            if isinstance(count,int):
                by=' \u00b7 '.join(filter(None,[by,str(count)+(' track' if count==1 else ' tracks')]))
        if kind=='Saved Albums':
            by=' \u00b7 '.join(filter(None,[by,(obj.get('release_date') or '')[:4]]))
        rows.append(dict(title=clean(obj.get('name')) or 'Unavailable',sub=clean(by) if uri else 'Unavailable',
                         uri=uri,cover=artwork(obj),duration=obj.get('duration_ms') or 0,
                         explicit=bool(obj.get('explicit')),album=clean((obj.get('album') or {}).get('name')),
                         added=clean(row.get('added_at'))))
    following=data.get('next') or ''
    cursor=int(parse_qs(urlsplit(following).query).get('offset',[offset+size])[0])
    return dict(rows=rows,more=bool(following) and offset<cursor<=100000,
                offset=offset,cursor=cursor,total=data.get('total') or 0)

def play(uri):
    if not URI.fullmatch(uri): raise Failure('Unavailable')
    ctl=['./soloist','ctl','--ws','127.0.0.1:8765']
    def run(*args):
        return subprocess.run(ctl+list(args),timeout=6,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL).returncode
    # A user selection can arrive before Soloist restores the stored session.
    deadline=time.monotonic()+20
    while True:
        status=subprocess.run(ctl+['status'],timeout=3,stdout=subprocess.PIPE,
                              stderr=subprocess.DEVNULL,text=True).stdout.splitlines()
        flags={s.strip() for s in status}
        if 'logged in: yes' in flags: break
        if time.monotonic()>=deadline: raise Failure('Check connection or sign-in')
        time.sleep(1)
    if 'active device: yes' not in flags and run('activate'):
        raise Failure('Unable to activate player')
    if run('play',uri): raise Failure('Playback unavailable')

def main(args):
    os.umask(0o077)
    if args[0]=='link': return authorize(args[1])
    if args[0]=='logout':
        AUTH.unlink(missing_ok=True)
        return clear_cache()
    if args[0]=='play': return play(args[1])
    try:
        result=page(args[0],int(args[1]),24 if args[2:]==['scroll'] else SIZE)
    except HTTPError as e:
        msg={400:'Check app settings or sign in again',401:'Sign in again',403:'Access restricted by Spotify',
             404:'Tracks unavailable. Try Play all',429:'Rate limited. Try later'}.get(e.code,'Spotify unavailable')
        result=dict(error=msg)
    except Failure as e: result=dict(error=str(e))
    except Exception: result=dict(error='Check Wi-Fi and try again')
    print(json.dumps(result,ensure_ascii=False))

if __name__=='__main__':
    try: main(sys.argv[1:])
    except Exception:
        sys.exit('Spotify request failed')
