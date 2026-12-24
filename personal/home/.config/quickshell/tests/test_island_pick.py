import importlib.util
from pathlib import Path
import unittest
from unittest.mock import Mock
spec = importlib.util.spec_from_file_location('island_pick', Path(__file__).resolve().parents[1] / 'scripts/island_pick.py')
picker = importlib.util.module_from_spec(spec)
spec.loader.exec_module(picker)

class PickerClientTest(unittest.TestCase):
    def test_selected_and_acknowledged(self):
        ipc = Mock(side_effect=[{}, {'state':'pending'}, {'ok':True,'state':'selected','paths':['/a','/b']}, {}])
        self.assertEqual(picker.pick('qs','files','/home',5,ipc=ipc,clock=lambda:0,sleep=lambda _:None), {'state':'selected','paths':['/a','/b']})
        self.assertEqual([x.args[1] for x in ipc.call_args_list], ['pick','result','result','acknowledge'])
        self.assertEqual(len({x.args[2] for x in ipc.call_args_list}),1)
    def test_timeout_cancels_and_acknowledges(self):
        ipc = Mock(return_value={})
        clock = Mock(side_effect=[0,2])
        with self.assertRaises(TimeoutError):
            picker.pick('qs','file','/home',1,ipc=ipc,clock=clock)
        self.assertEqual([x.args[1] for x in ipc.call_args_list], ['pick','cancel','acknowledge'])
    def test_rejects_malformed_path(self):
        ipc = Mock(side_effect=[{}, {'state':'selected','path':'relative'}, {}, {}])
        with self.assertRaisesRegex(RuntimeError,'Invalid picker result'):
            picker.pick('qs','file','/home',1,ipc=ipc,clock=lambda:0)
        self.assertEqual([x.args[1] for x in ipc.call_args_list], ['pick','result','cancel','acknowledge'])
