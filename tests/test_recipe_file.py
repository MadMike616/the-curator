"""Portable configuration, encryption, editing and report parity. No game launch."""
from pathlib import Path
from copy import deepcopy
from unittest import mock
import argparse,sys,unittest,tomllib
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
import editor_core as core,recipe_file as files
parser=argparse.ArgumentParser();parser.add_argument('--mod',type=Path,required=True);parser.add_argument('--output',type=Path,required=True);ARGS=parser.parse_args()
SESSION=core.Session(ARGS.mod);BOOK=files.make_book(SESSION.model,SESSION.catalog,SESSION.name)
ARGS.output=ARGS.output.resolve()
ARGS.output.mkdir(parents=True,exist_ok=True)
class Recipes(unittest.TestCase):
    def test_public_roundtrip_and_not_plain_toml(self):
        raw,key=files.encode(BOOK);self.assertIsNone(key);self.assertFalse(files.inspect(raw)[0])
        self.assertEqual(core.model_from(files.decode(raw)[0]),SESSION.model)
        with self.assertRaises((UnicodeError,tomllib.TOMLDecodeError)):tomllib.loads(raw.decode('utf-8'))
    def test_encrypted_wrong_password_and_tamper(self):
        raw,key=files.encode(BOOK,'correct-password-123');self.assertTrue(files.inspect(raw)[0]);self.assertEqual(len(key),32)
        self.assertEqual(files.decode(raw,'correct-password-123')[0],BOOK)
        with self.assertRaises(ValueError):files.decode(raw,'wrong-password')
        changed=bytearray(raw);changed[-1]^=1
        with self.assertRaises(ValueError):files.decode(bytes(changed),'correct-password-123')
        with self.assertRaises(files.PasswordRequired):files.decode(raw)
    def test_aes_gcm_known_vector(self):
        cipher,tag=files.aes(bytes(16),bytes(32),bytes(12),b'')
        self.assertEqual(cipher.hex(),'cea7403d4d606b6e074ec5d3baf39d18')
        self.assertEqual(tag.hex(),'d0d1c8a799996bf0265b98b5d48ab919')
    def test_local_unlock_cache_is_bound_to_exact_file(self):
        path=ARGS.output/'protected.curator';raw,key=files.encode(BOOK,'correct-password-123');path.write_bytes(raw)
        files.key_path(path).write_bytes(files.cache_bytes(raw,key));self.assertEqual(files.read(path)[0],BOOK)
        other,_=files.encode(BOOK,'correct-password-123');path.write_bytes(other)
        with self.assertRaises(files.PasswordRequired):files.read(path)
    def test_password_change_removal_and_no_cached_plain_password(self):
        path=ARGS.output/'editable.curator';key,salt=files.save(path,BOOK,'first-password-123')
        changed=deepcopy(BOOK);changed['recipe-book']['name']='Edited';key,salt=files.save(path,changed,reuse=(key,salt))
        self.assertEqual(files.read(path,'first-password-123')[0]['recipe-book']['name'],'Edited')
        files.save(path,changed,'second-password-456')
        with self.assertRaises(ValueError):files.read(path,'first-password-123')
        files.save(path,changed);self.assertIsNone(files.read(path)[1]);self.assertNotIn(b'second-password',path.read_bytes())
    def test_empty_stock_and_custom_tabs_survive(self):
        model=deepcopy(SESSION.model);model['categories']=['Custom A','Custom B'];model['stock']=[]
        book=files.make_book(model,SESSION.catalog,'Custom');self.assertEqual(core.model_from(files.decode(files.encode(book)[0])[0]),model)
    def test_reports_first_match_quality_and_quest_protection(self):
        book=deepcopy(BOOK);book['scrap']['rules']=[{'id':'first','codes':['cap'],'qualities':[2],'outputs':[{'code':'r01'}]},
          {'id':'later','types':['armo'],'outputs':[{'code':'r02'}]}]
        report=files.outcomes(book);first=report[0]['inputs'];later=report[1]['inputs']
        self.assertIn(('cap',SESSION.catalog['cap'].name,2),first);self.assertNotIn(('cap',SESSION.catalog['cap'].name,2),later)
        self.assertIn(('cap',SESSION.catalog['cap'].name,7),later)
        self.assertFalse(any(SESSION.catalog[c].quest for e in report for c,_,_ in e['inputs']))
    def test_report_independent_and_weighted_probabilities(self):
        import recipe_viewer as viewer
        rule={'id':'demo','failure_chance_percent':20,'output_mode':'independent','outputs':[{'code':'r01','chance_percent':50}]}
        text=viewer.describe(BOOK,{'rule':rule,'inputs':[]});self.assertIn('40%',text)
        rule.update(output_mode='weighted',rolls=2);rule['outputs']=[{'code':'r01','weight':1},{'code':'r02','weight':3}]
        self.assertIn('35%',viewer.describe(BOOK,{'rule':rule,'inputs':[]}))
    def test_stale_file_save_refused(self):
        path=ARGS.output/'stale.curator';files.save(path,BOOK);old=path.read_bytes();files.save(path,BOOK)
        path.write_bytes(path.read_bytes()+b'x')
        with self.assertRaises(files.FileError):files.save(path,BOOK,expected=old)
    def test_size_header_and_corruption_limits(self):
        raw,_=files.encode(BOOK)
        for bad in [raw[:10],b'x'*len(raw),raw+b'x']:
            with self.assertRaises(ValueError):files.decode(bad)
        corrupt=bytearray(raw);corrupt[100]^=1
        with self.assertRaises(ValueError):files.decode(bytes(corrupt))
    def test_default_no_password_and_viewer_ui(self):
        import tkinter as tk,recipe_viewer as ui
        root=tk.Tk();root.withdraw()
        try:
            dialog=ui.Protection.__new__(ui.Protection);dialog.initial=False;dialog.reusable=False;dialog.body(tk.Frame(root))
            self.assertFalse(dialog.protected.get());self.assertTrue(all(str(e.cget('state'))=='disabled' for e in dialog.entries))
            path=ARGS.output/'public-ui.curator';files.save(path,BOOK)
            viewer=ui.Viewer(root,path,files.read(path));root.update_idletasks()
            self.assertEqual(len(viewer.rules.get_children()),len(files.outcomes(BOOK)))
            self.assertIn('Failure:',viewer.text.get('1.0','end'))
            if BOOK['scrap'].get('lottery',{}).get('enabled'):self.assertIn('per draw',viewer.text.get('1.0','end'))
        finally:root.destroy()
    def test_active_file_session_plan_syncs_and_preserves_metadata(self):
        import shutil
        root=ARGS.output/'fixture';mod=root/'mods/Demo';mod.mkdir(parents=True,exist_ok=True)
        # A small linked fixture is unnecessary: supply the already-read catalog.
        config=mod/'d2rloader/config'/core.CONFIG_NAME;config.parent.mkdir(parents=True,exist_ok=True)
        config.write_bytes(SESSION.originals[SESSION.config]);mirror=root/'d2rloader/I Hate TOMLs/Demo'/core.CONFIG_NAME;mirror.parent.mkdir(parents=True,exist_ok=True);mirror.write_bytes(config.read_bytes())
        strings=mod/'Demo.mpq/data/local/lng/strings/ui.json';strings.parent.mkdir(parents=True,exist_ok=True);strings.write_bytes(SESSION.originals[SESSION.strings])
        active=mod/files.RELATIVE;active.parent.mkdir(parents=True,exist_ok=True);active.write_bytes(files.encode(BOOK)[0])
        with mock.patch.object(core,'load_catalog',return_value=SESSION.catalog):session=core.Session(mod)
        changed=deepcopy(session.model);changed['categories'][0]='New tab'
        for profile in core.STOCK_PROFILES:
            for entry in changed[profile]:
                if entry['category']==session.model['categories'][0]:entry['category']='New tab'
        plan,_=session.plan(changed,session.name)
        self.assertEqual(core.model_from(files.decode(plan[active.resolve()] if active.resolve() in plan else plan[active])[0]),changed)
        self.assertEqual(tomllib.loads(plan[config].decode('utf-8-sig'))['iht'],session.document['iht'])
        if session.document.get('iht',{}).get('exclude') is True:self.assertIsNone(plan[mirror])
        else:self.assertEqual(plan[config],plan[mirror])
if __name__=='__main__':unittest.main(argv=[sys.argv[0]],verbosity=2)
