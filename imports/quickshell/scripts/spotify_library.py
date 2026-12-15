#!/usr/bin/env python3
"""Optional Spotify library integration. Only explicit login and visible-panel
requests do work; tokens never cross the QML process protocol or argv."""
import argparse
import base64
import contextlib
import fcntl
import hashlib
import http.server
import json
import os
from pathlib import Path
import re
import secrets
import stat
import tempfile
import time
import urllib.error
import urllib.parse
import urllib.request
import webbrowser

REDIRECT = 'http://127.0.0.1:8765/callback'
SCOPES = 'user-library-read user-library-modify'
ACCOUNTS = 'https://accounts.spotify.com/api/token'
API = 'https://api.spotify.com/v1/me/library'
TRACK = re.compile(r'spotify:track:[A-Za-z0-9]{22}\Z')

class Failure(Exception):
    pass

class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, req, fp, code, msg, headers, newurl):
        return None


def request(url, method='GET', data=None, token=None):
    headers = {'Accept': 'application/json'}
    if token:
        headers['Authorization'] = 'Bearer ' + token
    if data is not None:
        data = urllib.parse.urlencode(data).encode()
        headers['Content-Type'] = 'application/x-www-form-urlencoded'
    req = urllib.request.Request(url, data=data, headers=headers, method=method)
    try:
        with urllib.request.build_opener(NoRedirect()).open(req, timeout=8) as response:
            raw = response.read(65537)
            if len(raw) > 65536:
                raise Failure('Spotify response too large')
            return json.loads(raw) if raw else None
    except urllib.error.HTTPError as exc:
        if exc.code == 429:
            retry = exc.headers.get('Retry-After', '')
            raise Failure('Rate limited; retry later' + (f' ({retry}s)' if retry.isdigit() else '')) from None
        if exc.code == 403:
            raise Failure('Spotify denied access; check app access and Premium requirements') from None
        if exc.code in (400, 401):
            raise Failure('Spotify authorization rejected; login again') from None
        raise Failure(f'Spotify HTTP {exc.code}') from None
    except (OSError, ValueError):
        raise Failure('Spotify connection or response failed') from None


def state_dir():
    return Path(os.environ.get('XDG_STATE_HOME', str(Path.home()/'.local/state'))) / 'quickshell-spotify'


@contextlib.contextmanager
def locked():
    folder = state_dir()
    folder.mkdir(mode=0o700, parents=True, exist_ok=True)
    info = folder.lstat()
    if not stat.S_ISDIR(info.st_mode) or info.st_uid != os.getuid() or info.st_mode & 0o077:
        raise Failure('Spotify state directory must be private (0700)')
    fd = os.open(folder/'lock', os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW, 0o600)
    with os.fdopen(fd, 'w') as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            raise Failure('Another Spotify request is in progress') from None
        yield folder/'tokens.json'


def load(path):
    try:
        fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    except FileNotFoundError:
        raise Failure('Not connected: run make spotify-login CLIENT_ID=…') from None
    with os.fdopen(fd, 'r') as stream:
        info = os.fstat(stream.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid() or info.st_mode & 0o077:
            raise Failure('Spotify token file must be private (0600)')
        try:
            data = json.loads(stream.read(65537))
            if not isinstance(data, dict) or not all(isinstance(data.get(k), str) and data[k] for k in ('client_id','access_token','refresh_token')):
                raise ValueError()
            return data
        except (ValueError, TypeError):
            raise Failure('Invalid Spotify login state; login again') from None


def store(path, data):
    fd, name = tempfile.mkstemp(prefix='.tokens-', dir=path.parent)
    try:
        with os.fdopen(fd, 'w') as stream:
            json.dump(data, stream)
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(name, path)
    finally:
        if os.path.exists(name): os.unlink(name)


def token_state(response, client_id, old_refresh=''):
    if not isinstance(response, dict): raise Failure('Invalid token response')
    access, refresh = response.get('access_token'), response.get('refresh_token', old_refresh)
    expires = response.get('expires_in')
    if not isinstance(access, str) or not access or not isinstance(refresh, str) or not refresh or type(expires) is not int or expires <= 0:
        raise Failure('Invalid token response')
    if 'scope' in response and not set(SCOPES.split()).issubset(str(response['scope']).split()):
        raise Failure('Library permissions not granted')
    return {'client_id': client_id, 'access_token': access, 'refresh_token': refresh, 'expires_at': time.time() + expires}


def access_token(path):
    saved = load(path)
    expiry = saved.get('expires_at', 0)
    if type(expiry) in (int, float) and expiry > time.time() + 60:
        return saved['access_token']
    data = request(ACCOUNTS, 'POST', {'grant_type':'refresh_token','refresh_token':saved['refresh_token'],'client_id':saved['client_id']})
    updated = token_state(data, saved['client_id'], saved['refresh_token'])
    store(path, updated)
    return updated['access_token']


def library(path, action, uri):
    if not TRACK.fullmatch(uri): raise Failure('Unsupported Spotify track identity')
    token = access_token(path)
    query = '?' + urllib.parse.urlencode({'uris':uri})
    if action == 'check':
        value = request(API+'/contains'+query, token=token)
        if not isinstance(value,list) or len(value)!=1 or type(value[0]) is not bool:
            raise Failure('Invalid Spotify library response')
        return value[0]
    request(API+query, 'PUT' if action=='save' else 'DELETE', token=token)
    return action == 'save'


def login(path, client_id):
    if not re.fullmatch(r'[a-fA-F0-9]{32}',client_id): raise Failure('Supply your Spotify app client ID')
    verifier = secrets.token_urlsafe(64)
    challenge = base64.urlsafe_b64encode(hashlib.sha256(verifier.encode()).digest()).decode().rstrip('=')
    state = secrets.token_urlsafe(32)
    result = {}
    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, *_): pass
        def do_GET(self):
            parsed = urllib.parse.urlsplit(self.path)
            params = urllib.parse.parse_qs(parsed.query)
            valid = parsed.path == '/callback' and params.get('state') == [state]
            if valid:
                result['code'] = params.get('code',[''])[0]
                result['done'] = True
            self.send_response(200 if valid else 400)
            self.send_header('Content-Type','text/plain; charset=utf-8')
            self.end_headers()
            self.wfile.write(b'Return to your terminal.' if valid else b'Invalid callback.')
    url = 'https://accounts.spotify.com/authorize?' + urllib.parse.urlencode({'response_type':'code','client_id':client_id,'scope':SCOPES,'redirect_uri':REDIRECT,'state':state,'code_challenge_method':'S256','code_challenge':challenge})
    with http.server.HTTPServer(('127.0.0.1',8765),Handler) as server:
        server.timeout = 1
        # Avoid an unbounded accepted connection monopolizing the callback.
        server.get_request = _timed_accept(server.get_request)
        print('Authorize in your browser (120 seconds):\n'+url, flush=True)
        webbrowser.open(url)
        deadline = time.monotonic()+120
        while time.monotonic()<deadline and not result.get('done'): server.handle_request()
    if not result.get('code'): raise Failure('Authorization denied or timed out')
    response = request(ACCOUNTS,'POST',{'grant_type':'authorization_code','client_id':client_id,'code':result['code'],'redirect_uri':REDIRECT,'code_verifier':verifier})
    store(path, token_state(response,client_id))


def _timed_accept(accept):
    def timed():
        connection, addr = accept()
        connection.settimeout(2)
        return connection, addr
    return timed


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action', choices=('login','logout','check','save','remove'))
    parser.add_argument('value', nargs='?', default='')
    args=parser.parse_args()
    try:
        with locked() as path:
            if args.action=='login':
                login(path,args.value); result={'ok':True}
            elif args.action=='logout':
                path.unlink(missing_ok=True); result={'ok':True}
            else:
                result={'ok':True,'saved':library(path,args.action,args.value)}
    except (Failure,OSError) as exc:
        result={'ok':False,'error':str(exc) if isinstance(exc,Failure) else 'Local Spotify state unavailable'}
    print(json.dumps(result))
    return 0 if result['ok'] else 1

if __name__=='__main__': raise SystemExit(main())
