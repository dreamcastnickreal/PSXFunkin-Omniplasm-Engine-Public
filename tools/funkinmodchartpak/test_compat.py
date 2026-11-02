import importlib.util
import json
import os
import tempfile
import unittest


MODULE_PATH = os.path.join(os.path.dirname(__file__), 'funkinmodchartpak.py')
SPEC = importlib.util.spec_from_file_location('funkinmodchartpak', MODULE_PATH)
pak = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(pak)


class EngineAdapterTests(unittest.TestCase):
    def import_source(self, suffix, content, engine='auto'):
        with tempfile.NamedTemporaryFile('w', suffix=suffix, encoding='utf-8', delete=False) as source:
            source.write(content)
            path = source.name
        try:
            collector = pak.Collector()
            pak.run_modchart_file(path, collector, engine=engine)
            return collector
        finally:
            os.remove(path)

    def test_nightmare_vision_queue_operations_convert_steps_and_percent(self):
        collector = self.import_source(
            '.hx',
            'modManager.queueSet(4, "movex", 12, 0);\n'
            'modManager.queueEaseP(8, 12, "movey", 50, "quadIn", 1);')
        self.assertEqual(len(collector.ops), 2)
        self.assertEqual(collector.ops[0][1:], (1.0, 0.0, 'instant',
                                                [('movex', 12.0, None)], 2))
        self.assertEqual(collector.ops[1][1:], (2.0, 1.0, 'inquad',
                                                [('movey', 0.5, None)], 1))

    def test_auto_detects_nightmare_vision_queue_api(self):
        collector = self.import_source('.hxs', 'queueSet(12, "rotationz", 90);')
        self.assertEqual(len(collector.ops), 1)
        self.assertEqual(collector.ops[0][1], 3.0)

    def test_psych_hscript_step_gates_map_steps_to_beats(self):
        collector = self.import_source(
            '.hscript', 'if (curStep == 16) setMod("movex", 24);', 'psych')
        self.assertEqual(len(collector.ops), 1)
        self.assertEqual(collector.ops[0][1], 4.0)

    def test_psych_and_kade_lua_note_tweens(self):
        source = ("function onUpdate()\n"
                  "  noteTweenX('receptor', 4, 640, 1, 'linear')\n"
                  "end\n")
        for engine in ('psych', 'kade'):
            with self.subTest(engine=engine):
                collector = self.import_source('.lua', source, engine)
                self.assertEqual(len(collector.ops), 1)
                self.assertEqual(collector.ops[0][4][0][0], 'movex')

    def test_vslice_json_timeline_adapter(self):
        collector = self.import_source(
            '.json',
            json.dumps({'events': [{'beat': 2, 'type': 'set',
                                    'mod': 'movey', 'value': 9}]}),
            'vslice')
        self.assertEqual(len(collector.ops), 1)
        self.assertEqual(collector.ops[0][4][0][0:2], ('movey', 9.0))

    def test_bumpyperiod_default_does_not_change_bumpy_motion(self):
        collector = self.import_source(
            '.lua',
            'setdefault { 100, "bumpyperiod" }\n'
            'set { 4, 50, "bumpy" }\n')
        self.assertEqual(collector.defaults, {'bumpyperiod': 100.0})
        self.assertEqual(collector.ops[0][4][0], ('bumpy', 0.5, None))

    def test_rejects_non_json_vslice_script(self):
        with self.assertRaises(pak.ModchartError):
            self.import_source('.hx', 'function update() {}', 'vslice')

    def test_all_merges_lua_callback_and_native_dsl_operations_once(self):
        source = ("function onUpdate()\n"
                  "  noteTweenX('receptor', 4, 640, 1, 'linear')\n"
                  "end\n"
        "set { 2, 10, 'movey' }\n")
        collector = self.import_source('.lua', source, 'all')
        self.assertEqual(len(collector.ops), 2)
        self.assertEqual([op[4][0][0] for op in collector.ops],
                         ['movex', 'movey'])
        self.assertTrue(any('all engine mode merges' in warning
                            for warning in collector.warnings))

    def test_all_merges_generic_haxe_and_nightmare_vision_operations_once(self):
        source = ('if (curStep == 16) setMod("movex", 24);\n'
                  'modManager.queueSet(12, "rotationz", 90, 1);')
        collector = self.import_source('.hx', source, 'all')
        self.assertEqual(len(collector.ops), 2)
        self.assertEqual([op[4][0][0] for op in collector.ops],
                         ['movex', 'rotationz'])


if __name__ == '__main__':
    unittest.main()
