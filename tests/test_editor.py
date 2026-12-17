"""Preservation, validation, rollback and draft/UI checks. Never writes the active mod."""
from pathlib import Path
from copy import deepcopy
from unittest import mock
import argparse,json,shutil,sys,tomllib,unittest,uuid,subprocess
from types import SimpleNamespace

SOURCE=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(SOURCE/'tools'))
import editor_core as core

parser=argparse.ArgumentParser();parser.add_argument('--mod',type=Path,required=True);parser.add_argument('--output',type=Path,required=True)
ARGS=parser.parse_args();ARGS.output.mkdir(parents=True,exist_ok=True)
SESSION=core.Session(ARGS.mod)
EXAMPLES=tomllib.loads((SOURCE/'config/scrap-rules-example.toml').read_text())['scrap']


class EditorTests(unittest.TestCase):
    def setUp(self):
        self.root=(ARGS.output/('case-'+uuid.uuid4().hex)).resolve();self.root.mkdir()
        self.model=deepcopy(SESSION.model);self.model['scrap']=deepcopy(EXAMPLES)
        if not self.model['stock']:self.model['stock']=[{'code':'cap','category':self.model['categories'][0],'quantity':1,'quality':2}]

    def tearDown(self):
        self.assertTrue(self.root.is_relative_to(ARGS.output.resolve()))
        shutil.rmtree(self.root)

    def test_actual_catalog_and_roundtrip(self):
        self.assertGreater(len(SESSION.catalog),700);self.assertTrue(self.model['stock'])
        self.assertIn('armo',SESSION.catalog['cap'].types)
        self.assertFalse(any('ÿc' in item.name for item in SESSION.catalog.values()))
        raw=SESSION.originals[SESSION.config];out=core.update_config(raw,self.model)
        self.assertEqual(core.model_from(tomllib.loads(out.decode('utf-8-sig'))),self.model)
        self.assertEqual(tomllib.loads(out.decode())['iht'],SESSION.document['iht'])
        core.validate(self.model,SESSION.catalog)

    def test_preserve_unowned_tables_metadata_and_multiline_literals(self):
        raw=b'''# creator notes\nmessage = """\n[[stock]]\nnot a real table\n"""\n["town-vendor"]\nenabled = false # leave this comment\ncategories = [\n "Runes/Gems", "Gear", "Misc",\n]\nfuture_untouched = "keep me"\n[iht]\nexclude = true\nplugin_id = "madmike-town-vendor"\n[installer]\ncomplete = true\nrevision = 12\n[another-plugin]\nuser_value = [1, 2, 3]\n'''
        out=core.update_config(raw,self.model);doc=tomllib.loads(out.decode())
        for value in [b'# creator notes',b'enabled = false # leave this comment',b'future_untouched = "keep me"',b'[installer]\ncomplete = true\nrevision = 12',b'[another-plugin]\nuser_value = [1, 2, 3]']:
            self.assertIn(value,out)
        self.assertEqual(doc['iht'],{'exclude':True,'plugin_id':'madmike-town-vendor'})
        self.assertEqual(doc['message'],'[[stock]]\nnot a real table\n')
        self.assertFalse(doc['town-vendor']['enabled'])

    def test_empty_profiles_do_not_restore_native_fallback_stock(self):
        self.model['stock']=[]
        raw=SESSION.originals[SESSION.config]
        first=core.update_config(raw,self.model);second=core.update_config(first,self.model)
        doc=tomllib.loads(second.decode());self.assertEqual(doc['stock'],[])
        self.assertEqual(core.model_from(doc),self.model)

    def test_quoted_headers_multiline_strings_bom_and_crlf(self):
        raw=b'\xef\xbb\xbftext = \'\'\'\r\n[scrap]\r\n\'\'\'\r\n[\'town-vendor\']\r\nenabled = true\r\ncategories=["Runes/Gems", "Gear", "Misc"]\r\n[["stock"]]\r\ncode="cap"\r\ncategory="Gear"\r\n[iht]\r\nexclude=true\r\n'
        out=core.update_config(raw,self.model);self.assertTrue(out.startswith(b'\xef\xbb\xbf'));self.assertNotIn(b'\n',out.replace(b'\r\n',b''))
        self.assertEqual(tomllib.loads(out.decode('utf-8-sig'))['text'],'[scrap]\n')

    def test_name_changes_only_owned_record_in_all_languages(self):
        row={'id':65000,'Key':core.NAME_KEY,**{lang:'Old' for lang in core.LANGUAGES}}
        raw=('// header\n[\n'+json.dumps({'id':1,'Key':'other','enUS':'http://keep/path'})+',\n'+json.dumps(row)+',\n]\n').encode()
        out=core.rename_merchant(raw,'Archivist Æther')
        after=json.loads(core.clean_json(out.decode()))
        self.assertEqual(after[0],{'id':1,'Key':'other','enUS':'http://keep/path'})
        self.assertEqual(after[1]['id'],65000)
        for lang in core.LANGUAGES:self.assertEqual(after[1][lang],'Archivist Æther')
        self.assertTrue(out.startswith(b'// header'))

    def test_editor_and_dll_constraints_agree(self):
        for change in [lambda m:m.update(categories=['x']*2),lambda m:m['stock'][0].update(code='nonexistent'),
                       lambda m:m['stock'][0].update(quantity=0),lambda m:m['stock'][0].update(quality=5),
                       lambda m:m['scrap']['rules'][0].update(failure_chance_percent=float('nan')),
                       lambda m:m['scrap']['rules'][0].update(output_mode='wrong'),
                       lambda m:m['scrap']['rules'][0]['outputs'][0].update(weight=0),
                       lambda m:m['scrap']['rules'][0]['outputs'][0].update(quality=9),
                       lambda m:m['scrap']['rules'][0].update(types=['oops'])]:
            candidate=deepcopy(self.model);change(candidate)
            with self.assertRaises(ValueError):core.validate(candidate,SESSION.catalog)

    def test_backup_rollback_and_stale_file_refusal(self):
        mod=self.root/'mods/Demo';mod.mkdir(parents=True)
        first=mod/'d2rloader/config/one.toml';second=mod/'d2rloader/config/two.toml'
        first.parent.mkdir(parents=True);first.write_bytes(b'old1');second.write_bytes(b'old2')
        originals={first:b'old1',second:b'old2'};plan={first:b'new1',second:b'new2'}
        real=core.atomic_write;count=0
        def flaky(path,raw):
            nonlocal count
            count+=1
            if count==2:raise OSError('simulated second-file failure')
            real(path,raw)
        with mock.patch.object(core,'atomic_write',flaky):
            with self.assertRaises(OSError):core.commit(mod,plan,originals,check_running=lambda:[])
        self.assertEqual(first.read_bytes(),b'old1');self.assertEqual(second.read_bytes(),b'old2')
        backup=core.commit(mod,plan,originals,check_running=lambda:[])
        self.assertEqual(first.read_bytes(),b'new1');self.assertEqual(second.read_bytes(),b'new2')
        self.assertEqual((backup/'originals/mods/Demo/d2rloader/config/one.toml').read_bytes(),b'old1')
        with self.assertRaises(RuntimeError):core.commit(mod,plan,originals,check_running=lambda:[])

    def test_save_refuses_running_loader(self):
        mod=self.root/'mods/Demo';mod.mkdir(parents=True);path=mod/'config.toml';path.write_bytes(b'old')
        with self.assertRaises(RuntimeError):core.commit(mod,{path:b'new'},{path:b'old'},check_running=lambda:['D2RLoader.exe'])
        self.assertEqual(path.read_bytes(),b'old');self.assertFalse((mod/'backups').exists())

    def test_config_size_matches_runtime_reader(self):
        raw=b'other_runtime_data = """'+b'x'*(16*1024*1024)+b'"""\n'
        with self.assertRaisesRegex(ValueError,'16 MiB'):core.update_config(raw,self.model)

    def test_process_inventory_fallback_fails_closed(self):
        denied=subprocess.CalledProcessError(1,['tasklist'])
        for result in ('[]','["D2RLoader"]'):
            with mock.patch.object(core.subprocess,'run',side_effect=[denied,SimpleNamespace(stdout=result)]):
                self.assertEqual(core.running_game(),json.loads(result))
        with mock.patch.object(core.subprocess,'run',side_effect=denied):
            with self.assertRaises(RuntimeError):core.running_game()

    def test_tk_stock_and_rule_drafts(self):
        import tkinter as tk
        import merchant_editor
        session=deepcopy(SESSION);session.model=deepcopy(self.model)
        root=tk.Tk();root.withdraw()
        try:
            app=merchant_editor.Editor(root,session);root.update_idletasks()
            unedited=deepcopy(app.model);app.store_rule();self.assertEqual(app.model,unedited)
            before=app.model['stock'][0]['quantity'];app.catalog_view.selection_set('r01');app.add_stock()
            self.assertEqual(app.model['stock'][0]['quantity'],before+1)
            app.rule_vars['failure_chance_percent'].set('12.34');app.store_rule()
            self.assertEqual(app.model['scrap']['rules'][0]['failure_chance_percent'],12.34)
            app.name.set('The Archivist');plan,_=session.plan(app.model,app.name.get())
            self.assertIn(session.strings,plan)
            if session.document.get('iht',{}).get('exclude') is True:self.assertIsNone(plan.get(session.mirror))
            else:self.assertIn(session.mirror,plan)
            import recipe_file
            self.assertEqual(core.model_from(recipe_file.decode(plan[session.recipe_file])[0]),app.model)
            self.assertNotIn('stock',tomllib.loads(plan[session.config].decode()))
        finally:root.destroy()


if __name__=='__main__':
    result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(EditorTests))
    sys.exit(not result.wasSuccessful())
