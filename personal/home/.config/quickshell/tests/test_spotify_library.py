import json
import os
from pathlib import Path
import sys
import tempfile
import time
import unittest
from unittest.mock import patch
from urllib.parse import parse_qs, urlsplit
sys.path.insert(0, str(Path(__file__).resolve().parents[1]/'scripts'))
import spotify_library as S
URI='spotify:track:7a3LWj5xSFhFRYmztS8wgK'

class SpotifyLibraryTests(unittest.TestCase):
    def setUp(self):
        self.temp=tempfile.TemporaryDirectory(); self.addCleanup(self.temp.cleanup)
        self.env=patch.dict(os.environ,{'XDG_STATE_HOME':self.temp.name}); self.env.start(); self.addCleanup(self.env.stop)
    def state(self):
        return {'client_id':'a'*32,'access_token':'a-token','refresh_token':'r-token','expires_at':time.time()+3600}
    def test_private_atomic_storage_and_logout(self):
        with S.locked() as p:
            S.store(p,self.state()); self.assertEqual(p.stat().st_mode&0o777,0o600)
            self.assertEqual(p.parent.stat().st_mode&0o777,0o700)
            self.assertEqual(S.load(p)['refresh_token'],'r-token')
            p.chmod(0o644)
            with self.assertRaises(S.Failure): S.load(p)
    def test_missing_token_no_network(self):
        with S.locked() as p, patch.object(S,'request') as req:
            with self.assertRaises(S.Failure): S.library(p,'check',URI)
            req.assert_not_called()
    def test_refresh_preserves_refresh_token_when_not_rotated(self):
        with S.locked() as p:
            state=self.state();state['expires_at']=0;S.store(p,state)
            with patch.object(S,'request',return_value={'access_token':'new','expires_in':3600}) as req:
                self.assertEqual(S.access_token(p),'new')
                self.assertEqual(S.load(p)['refresh_token'],'r-token')
                self.assertEqual(req.call_args.args[0],S.ACCOUNTS)
    def test_current_library_endpoints_and_identity(self):
        with S.locked() as p:
            S.store(p,self.state())
            for action,method,saved in [('check','GET',True),('save','PUT',True),('remove','DELETE',False)]:
                with patch.object(S,'request',return_value=[True] if action=='check' else None) as req:
                    self.assertEqual(S.library(p,action,URI),saved)
                    args=req.call_args.args
                    parsed=urlsplit(args[0]); self.assertEqual(parsed.hostname,'api.spotify.com')
                    self.assertEqual(parsed.path,'/v1/me/library'+('/contains' if action=='check' else ''))
                    self.assertEqual(parse_qs(parsed.query),{'uris':[URI]})
                    self.assertEqual(args[1] if len(args)>1 else 'GET',method)
                    self.assertEqual(req.call_args.kwargs['token'],'a-token')
    def test_invalid_uri_and_ambiguous_response_never_mutate(self):
        with S.locked() as p, patch.object(S,'request',return_value=[1]) as req:
            S.store(p,self.state())
            with self.assertRaises(S.Failure): S.library(p,'save','bad')
            req.assert_not_called()
            with self.assertRaises(S.Failure): S.library(p,'check',URI)
    def test_scope_and_malformed_token_validation(self):
        for result in ({'access_token':'a','expires_in':10},{'access_token':'a','refresh_token':'b','expires_in':10,'scope':'user-library-read'}):
            with self.assertRaises(S.Failure): S.token_state(result,'a'*32)
    def test_lock_rejects_concurrent_requests(self):
        with S.locked():
            with self.assertRaises(S.Failure):
                with S.locked(): pass
    def test_no_auth_redirect(self):
        self.assertIsNone(S.NoRedirect().redirect_request(None,None,302,None,None,'https://evil.example'))
