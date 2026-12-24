"""Assistant protocol, bounded output and explicit action contracts.

See docs/ASSISTANT.md. No network or personal account is used by these tests.
"""
import json
from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import island_assistant as assistant


class AssistantTests(unittest.TestCase):
    def bridge(self):
        sent, events = [], []
        bridge = assistant.Bridge(sent.append, events.append)
        return bridge, sent, events

    def reply(self, bridge, sent, result):
        bridge.receive({'id': sent[-1]['id'], 'result': result})

    def ready(self):
        bridge, sent, events = self.bridge()
        bridge.initialize()
        self.reply(bridge, sent, {})
        self.assertEqual(sent[-1]['method'], 'account/read')
        self.reply(bridge, sent, {'account': {'type': 'chatgpt'}})
        self.reply(bridge, sent, {'data': [{'model': assistant.MODEL}], 'nextCursor': None})
        self.assertEqual(events[-1]['kind'], 'ready')
        return bridge, sent, events

    def start_turn(self):
        bridge, sent, events = self.ready()
        bridge.command({'kind': 'ask', 'id': 7, 'text': 'Help me now', 'context': {'tasks': []}})
        self.assertEqual(sent[-1]['method'], 'thread/start')
        self.assertEqual(sent[-1]['params']['model'], 'gpt-6.1-sol')
        self.assertEqual(sent[-1]['params']['sandbox'], 'read-only')
        self.reply(bridge, sent, {'thread': {'id': 'thread-1'}, 'model': assistant.MODEL})
        self.assertEqual(sent[-1]['method'], 'turn/start')
        self.assertEqual(sent[-1]['params']['outputSchema'], assistant.OUTPUT_SCHEMA)
        self.reply(bridge, sent, {'turn': {'id': 'turn-1'}})
        return bridge, sent, events

    def test_followup_reuses_thread_and_exact_model(self):
        bridge, sent, events = self.start_turn()
        bridge.receive({'method': 'item/completed', 'params': {'threadId': 'thread-1', 'turnId': 'turn-1', 'item': {'type': 'agentMessage', 'text': json.dumps({'title': 'Next', 'body': 'Hello', 'actions': []})}}})
        bridge.receive({'method': 'turn/completed', 'params': {'threadId': 'thread-1', 'turn': {'id': 'turn-1', 'status': 'completed'}}})
        self.assertEqual(events[-1]['kind'], 'answer')
        self.assertEqual(events[-1]['id'], 7)
        bridge.command({'kind': 'ask', 'id': 8, 'text': 'And then?'})
        self.assertEqual(sent[-1]['method'], 'turn/start')
        self.assertEqual(sent[-1]['params']['threadId'], 'thread-1')

    def test_cancel_before_turn_id_interrupts_when_start_finishes(self):
        bridge, sent, events = self.ready()
        bridge.command({'kind': 'ask', 'id': 1, 'text': 'hello'})
        self.reply(bridge, sent, {'thread': {'id': 'thread-1'}, 'model': assistant.MODEL})
        pending = sent[-1]['id']
        bridge.command({'kind': 'cancel'})
        bridge.receive({'id': pending, 'result': {'turn': {'id': 'turn-1'}}})
        self.assertEqual(sent[-1]['method'], 'turn/interrupt')
        bridge.receive({'method': 'turn/completed', 'params': {'threadId': 'thread-1', 'turn': {'id': 'turn-1', 'status': 'interrupted'}}})
        self.assertEqual(events[-1]['kind'], 'cancelled')

    def test_no_model_substitution_or_silent_login(self):
        bridge, sent, events = self.bridge()
        bridge.initialize(); self.reply(bridge, sent, {})
        self.reply(bridge, sent, {'account': None})
        self.assertEqual(events[-1]['kind'], 'error')
        self.assertIn('codex login', events[-1]['message'])
        bridge, sent, events = self.bridge()
        bridge.initialize(); self.reply(bridge, sent, {})
        self.reply(bridge, sent, {'account': {'type': 'chatgpt'}})
        self.reply(bridge, sent, {'data': [{'model': 'different'}], 'nextCursor': 'next'})
        self.assertEqual(sent[-1]['params']['cursor'], 'next')
        self.reply(bridge, sent, {'data': [], 'nextCursor': None})
        self.assertEqual(events[-1]['kind'], 'error')
        self.assertIn(assistant.MODEL, events[-1]['message'])

    def test_stale_notifications_and_cancelled_answers_are_ignored(self):
        bridge, sent, events = self.start_turn()
        count = len(events)
        bridge.receive({'method': 'turn/completed', 'params': {'threadId': 'other', 'turn': {'id': 'x', 'status': 'failed'}}})
        self.assertEqual(len(events), count)
        bridge.command({'kind': 'cancel'})
        bridge.receive({'method': 'item/completed', 'params': {'threadId': 'thread-1', 'turnId': 'turn-1', 'item': {'type': 'agentMessage', 'text': '{"body":"late"}'}}})
        bridge.receive({'method': 'turn/completed', 'params': {'threadId': 'thread-1', 'turn': {'id': 'turn-1', 'status': 'completed'}}})
        self.assertEqual(events[-1]['kind'], 'cancelled')

    def test_unsafe_actions_are_removed_and_output_is_bounded(self):
        action = lambda kind, value: {'kind': kind, 'value': value, 'label': 'Open', 'detail': 'Details'}
        result = assistant.normalise_answer({'title': 'x' * 300, 'body': 'x' * 100000, 'actions': [action('link', 'javascript:alert(1)'), action('link', 'file:///etc/passwd'), action('panel', 'session'), action('link', 'https://example.com'), action('copy', 'hello'), action('shell', 'rm -rf /')]})
        self.assertLessEqual(len(result['body']), assistant.TEXT_LIMIT)
        self.assertEqual([x['kind'] for x in result['actions']], ['link', 'copy'])
        with self.assertRaises(ValueError): assistant.normalise_answer('not an object')

    def test_busy_request_is_rejected_without_overwriting_active_identity(self):
        bridge, sent, events = self.start_turn()
        bridge.command({'kind': 'ask', 'id': 8, 'text': 'second'})
        self.assertEqual(bridge.request_id, 7)
        self.assertEqual(events[-1]['id'], 8)
        self.assertEqual(events[-1]['kind'], 'error')


if __name__ == '__main__':
    unittest.main()
