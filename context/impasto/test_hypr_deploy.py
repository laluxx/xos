import ctypes
import ctypes.util
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import hypr_deploy as h

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'imports/hypr'
PLUGIN = '/nix/store/0123456789abcdfghijklmnpqrsvwxyz-virtual-desktops/lib/virtual-desktops.so'
# Fixture represents the intended compiler output, NOT proof the Monad code compiles.
def fixture():
    modules = ['monitors', 'autostart', 'env', 'look', 'animations', 'input', 'keybinds', 'windowrules', 'programs']
    return {'schema':1, 'kind':'impasto-hyprland-deployment', 'entrypoint':'hyprland.lua',
            'modules':modules, 'files':['hyprland.lua','hyprland.fnl'] +
            [f'modules/{m}.{ext}' for m in modules for ext in ('lua','fnl')] +
            ['lisp/hyprlisp.fnl','lisp/hyprlisp-reader.fnl','lisp/hyprlisp/api.fnl','lisp/hyprlisp/native.fnl',
             'scripts/screenshot.sh','scripts/clip.sh','scripts/restore-wallpaper.sh','scripts/wallpaper.sh',
             'icons/clips.svg','scheme/current.conf','apexshot.conf','xdph.conf'],
            'commands':['hyprctl','emacsclient','kitty','dolphin','gtk-launch','xdg-settings','caelestia','qs',
                        'grim','slurp','wl-copy','wpctl','brightnessctl','playerctl','hyprpicker','wayscriber',
                        'swww-daemon','awww','awww-daemon','gpu-screen-recorder','pactl','notify-send','mpv',
                        'killall','python3','dbus-update-activation-environment','bash','hyprpm','hyprshutdown'],
            'old_plugin':'/home/l/.local/lib/hypr/virtual-desktops.so',
            'external_configs':['quickshell/scripts/theme_manager.py']}

class DeployTests(unittest.TestCase):
    def test_exact_payload_and_original_untouched(self):
        d=fixture(); payload, report=h.plan(SOURCE,d,PLUGIN)
        self.assertEqual(len(payload),len(d['files']))
        for name,(data,mode) in payload.items():
            expected=(SOURCE/name).read_bytes()
            if name in ('modules/keybinds.fnl','modules/keybinds.lua'):
                expected=expected.replace(d['old_plugin'].encode(),PLUGIN.encode())
            self.assertEqual(data,expected,name)
        self.assertEqual(report['binding_calls']['source'],report['binding_calls']['staged'])
        self.assertGreater(report['binding_calls']['source'],70)
        self.assertFalse(report['runtime_verified'])
    def test_no_plugin_is_explicit_blocker(self):
        _, report=h.plan(SOURCE,fixture(),None)
        self.assertIn('plugin path unresolved',report['blockers'])
    def test_injection_and_unexpected_source_rejected(self):
        for value in ('/tmp/plugin.so',PLUGIN+"'; echo unsafe",PLUGIN+'/../x.so'):
            with self.assertRaises(ValueError): h.plan(SOURCE,fixture(),value)
        d=fixture(); d['files'].append('../private')
        with self.assertRaises(ValueError): h.plan(SOURCE,d,PLUGIN)
    def test_missing_module_or_symlink(self):
        with tempfile.TemporaryDirectory() as td:
            target=Path(td)/'hypr'; shutil.copytree(SOURCE,target)
            (target/'modules/programs.lua').unlink()
            with self.assertRaises((ValueError,OSError)): h.plan(target,fixture(),PLUGIN)
            (target/'modules/programs.lua').symlink_to(SOURCE/'modules/programs.lua')
            with self.assertRaises((ValueError,OSError)): h.plan(target,fixture(),PLUGIN)
    def test_relocation_count_fails_closed(self):
        with tempfile.TemporaryDirectory() as td:
            target=Path(td)/'hypr'; shutil.copytree(SOURCE,target)
            p=target/'modules/keybinds.lua'; p.write_bytes(p.read_bytes()+b'\n'+fixture()['old_plugin'].encode())
            with self.assertRaises(ValueError): h.plan(target,fixture(),PLUGIN)
    def test_stage_new_directory_and_manifest(self):
        payload, report=h.plan(SOURCE,fixture(),PLUGIN)
        with tempfile.TemporaryDirectory() as td:
            dest=Path(td)/'candidate'; h.stage(dest,payload,report,SOURCE)
            self.assertEqual((dest/'hyprland.lua').read_bytes(),payload['hyprland.lua'][0])
            self.assertTrue((dest/'scripts/clip.sh').stat().st_mode & 0o111)
            self.assertEqual(json.loads((dest/'xos-stage.json').read_text()),report)
            with self.assertRaises((ValueError,OSError)): h.stage(dest,payload,report,SOURCE)
    def test_unresolved_stage_rejected(self):
        payload, report=h.plan(SOURCE,fixture(),None)
        with tempfile.TemporaryDirectory() as td:
            dest=Path(td)/'candidate'
            with self.assertRaises(ValueError): h.stage(dest,payload,report,SOURCE)
            self.assertFalse(dest.exists())
    def test_stage_cannot_write_into_source(self):
        payload,report=h.plan(SOURCE,fixture(),PLUGIN)
        with self.assertRaises(ValueError): h.stage(SOURCE/'candidate',payload,report,SOURCE)
    def test_module_order_mismatch_is_not_silently_rewritten(self):
        d=fixture(); d['modules'][0], d['modules'][1] = d['modules'][1], d['modules'][0]
        with self.assertRaisesRegex(ValueError, 'module order'): h.plan(SOURCE,d,PLUGIN)
    def test_real_lua_syntax_without_executing_config(self):
        lib=ctypes.util.find_library('lua5.4')
        if not lib: self.skipTest('Lua 5.4 shared library unavailable')
        lua=ctypes.CDLL(lib)
        lua.luaL_newstate.restype=ctypes.c_void_p
        lua.luaL_loadbufferx.argtypes=[ctypes.c_void_p,ctypes.c_char_p,ctypes.c_size_t,ctypes.c_char_p,ctypes.c_char_p]
        lua.luaL_loadbufferx.restype=ctypes.c_int
        lua.lua_tolstring.argtypes=[ctypes.c_void_p,ctypes.c_int,ctypes.POINTER(ctypes.c_size_t)]
        lua.lua_tolstring.restype=ctypes.c_char_p
        lua.lua_close.argtypes=[ctypes.c_void_p]
        payload,_=h.plan(SOURCE,fixture(),PLUGIN)
        for name,(data,_) in payload.items():
            if not name.endswith('.lua'): continue
            for label, code in [('source',(SOURCE/name).read_bytes()),('staged',data)]:
                state=lua.luaL_newstate()
                self.assertTrue(state)
                try:
                    rc=lua.luaL_loadbufferx(state,code,len(code),name.encode(),b't')
                    error=lua.lua_tolstring(state,-1,None) if rc else b''
                    self.assertEqual(rc,0,(label,name,error))
                finally: lua.lua_close(state)
    def test_real_shell_syntax(self):
        if not shutil.which('bash'): self.skipTest('bash unavailable')
        payload,_=h.plan(SOURCE,fixture(),PLUGIN)
        for name,(data,_) in payload.items():
            if name.endswith('.sh'):
                result=subprocess.run(['bash','-n'],input=data,capture_output=True,timeout=5)
                self.assertEqual(result.returncode,0,(name,result.stderr))
    def test_compile_adapter_calls_real_api_contract(self):
        with patch('xos.monad.compile_module',return_value=fixture()) as compile_module:
            self.assertEqual(h.load_declaration(),fixture())
            compile_module.assert_called_once_with('context/impasto/hyprland.mon')

if __name__ == '__main__': unittest.main()
