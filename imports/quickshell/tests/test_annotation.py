import io
import sys
import unittest
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'scripts'))
import bind_annotation as bind
import install_annotation_font as font

class AnnotationTests(unittest.TestCase):
    def test_bind_conflicts_and_ownership(self):
        row=lambda key,mask=64,**extra:dict(key=key,modmask=mask,**extra)
        self.assertEqual(bind.classify([row('A',65)],'/usr/bin/qs'),'free')
        self.assertEqual(bind.classify([row('A',dispatcher='exec',arg='other')],'/usr/bin/qs'),'conflict')
        self.assertEqual(bind.classify([row('A',dispatcher='exec',arg=bind.base.ipc_command('/usr/bin/qs','annotation'))],'/usr/bin/qs'),'installed')
        self.assertEqual(bind.classify([row('',keycode=38)],'/usr/bin/qs'),'conflict')
        self.assertEqual(bind.classify([row('A',submap='resize',dispatcher='__lua',description=bind.DESC)],'/usr/bin/qs'),'conflict')
    def test_font_validation(self):
        with self.assertRaises(ValueError):font.read_bounded(io.BytesIO(b'html'))
        with self.assertRaises(ValueError):font.read_bounded(io.BytesIO(b'wOF2'+bytes(font.LIMIT)))
        self.assertEqual(font.read_bounded(io.BytesIO(b'wOF2demo')),b'wOF2demo')

    def test_settings_lua_dispatch_in_mock_compositor(self):
        """Exercise real Lua control flow if a system Lua shared library exists."""
        import ctypes as C
        import ctypes.util
        import subprocess
        libname=ctypes.util.find_library('lua5.4') or ctypes.util.find_library('lua5.3')
        if not libname:
            self.skipTest('system Lua unavailable')
        lua=C.CDLL(libname)
        lua.luaL_newstate.restype=C.c_void_p
        lua.luaL_openlibs.argtypes=[C.c_void_p]
        lua.lua_close.argtypes=[C.c_void_p]
        lua.luaL_loadstring.argtypes=[C.c_void_p,C.c_char_p];lua.luaL_loadstring.restype=C.c_int
        lua.lua_pcallk.argtypes=[C.c_void_p,C.c_int,C.c_int,C.c_int,C.c_longlong,C.c_void_p];lua.lua_pcallk.restype=C.c_int
        lua.lua_tolstring.argtypes=[C.c_void_p,C.c_int,C.c_void_p];lua.lua_tolstring.restype=C.c_char_p
        source=Path(__file__).resolve().parents[1]/'components/SettingsSummon.js'
        for toggle,current,expected in [(True,1,'close'),(True,2,'move,focus'),(False,1,'focus'),(False,2,'move,focus')]:
            request=subprocess.check_output(['node','-e', 'const s=require("fs").readFileSync(process.argv[1],"utf8");console.log(new Function(s+"\\nreturn request(42,"+process.argv[2]+")")());',str(source),str(toggle).lower()],text=True)
            harness=f'''local actions={{}}
local w={{mapped=true,pid=42,title="Settings",workspace={{id={current}}}}}
hl={{get_active_workspace=function() return {{id=1}} end,get_windows=function() return {{{{mapped=true,pid=7,title="Settings"}},w}} end,dsp={{window={{close=function(a) assert(a.window==w);return "close" end,move=function(a) assert(a.window==w and a.workspace.id==1 and a.follow==false);return "move" end}},focus=function(a) assert(a.window==w);return "focus" end}},dispatch=function(a) table.insert(actions,a) end}}
local function run()
{request}
end
run()
assert(table.concat(actions,",")=="{expected}",table.concat(actions,","))'''
            state=lua.luaL_newstate()
            try:
                lua.luaL_openlibs(state)
                code=lua.luaL_loadstring(state,harness.encode())
                if code==0: code=lua.lua_pcallk(state,0,0,0,0,None)
                self.assertEqual(code,0, lua.lua_tolstring(state,-1,None) if code else '')
            finally:lua.lua_close(state)
