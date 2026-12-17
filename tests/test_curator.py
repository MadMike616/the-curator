"""Optional compressed sections, editor preservation and cleanup rollback. MIT, MadMike."""
from pathlib import Path
from copy import deepcopy
from unittest import mock
import argparse,hashlib,itertools,json,sys,tempfile,tomllib,unittest
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
import editor_core as core,recipe_file as files,market_data
p=argparse.ArgumentParser();p.add_argument('--mod',type=Path,required=True);p.add_argument('--output',type=Path,required=True);ARGS=p.parse_args();ARGS.output.mkdir(parents=True,exist_ok=True)
SESSION=core.Session(ARGS.mod);FULL=SESSION.recipe_book

class Curator(unittest.TestCase):
    def test_excluded_creator_removes_its_iht_copy_and_does_not_recreate_it(self):
        session=deepcopy(SESSION);session.document.setdefault('iht',{})['exclude']=True
        session.originals[session.config]=b'[iht]\nexclude=true\n'
        session.originals[session.mirror]=b'[iht]\nexclude=true\n'
        plan,_=session.plan(session.model,session.name);self.assertIsNone(plan[session.mirror])
        session.originals[session.mirror]=None
        plan,_=session.plan(session.model,session.name);self.assertNotIn(session.mirror,plan)
        self.assertTrue(tomllib.loads(plan[session.config].decode())['iht']['exclude'])
    def test_creator_keeps_definitions_out_of_iht_toml_and_preserves_metadata(self):
        raw=b'# keep\r\nother = "untouched"\r\n["town-vendor"]\r\nenabled = false # keep\r\ncategories=["a","b","c"]\r\n[iht]\r\nexclude = true\r\nplugin_id = "madmike-town-vendor"\r\n[[stock]]\r\ncode="cap"\r\n[market]\r\nenabled=true\r\n[scrap]\r\nenabled=true\r\n'
        compact=core.compact_config(raw);self.assertEqual(core.compact_config(compact),compact)
        self.assertIn(b'enabled = false # keep',compact);self.assertIn(b'# keep\r\n',compact)
        self.assertEqual(tomllib.loads(compact.decode()),{'other':'untouched','town-vendor':{'enabled':False},'iht':{'exclude':True,'plugin_id':'madmike-town-vendor'}})
        plan,_=SESSION.plan(SESSION.model,SESSION.name)
        for path in (SESSION.config,SESSION.mirror):
            if path==SESSION.mirror and SESSION.document.get('iht',{}).get('exclude') is True:
                self.assertIsNone(plan.get(path));continue
            doc=tomllib.loads(plan[path].decode('utf-8-sig'));self.assertNotIn('stock',doc);self.assertNotIn('scrap',doc);self.assertNotIn('market',doc)
            self.assertEqual(doc['iht'],tomllib.loads((SESSION.originals[path] or SESSION.originals[SESSION.config]).decode('utf-8-sig'))['iht'])
        self.assertNotIn(SESSION.recipe_file,plan) # Compacting does not re-encode or reset definitions.
    def test_every_section_combination_is_optional_and_roundtrips(self):
        for choices in itertools.product([False,True],repeat=3):
            features=dict(zip(['shop','salvage','market'],choices))
            book=files.make_book(SESSION.model,SESSION.catalog,SESSION.name,extras=FULL,features=features)
            self.assertEqual('town-vendor' in book,features['shop']);self.assertEqual('scrap' in book,features['salvage']);self.assertEqual('market-catalog' in book,features['market'])
            raw,_=files.encode(book);self.assertEqual(files.decode(raw)[0],book)
            if not features['shop']:self.assertTrue(all(not core.model_from(book)[key] for key in core.STOCK_PROFILES))
    def test_market_member_is_compressed_independently_of_startup_settings(self):
        raw,_=files.encode(FULL);data=raw[files.HEADER.size:-32];magic,ordinary_size,market_size=files.PARTS.unpack_from(data)
        self.assertEqual(magic,files.PART_MAGIC);self.assertGreater(market_size,0)
        ordinary=tomllib.loads(files.compression(data[files.PARTS.size:files.PARTS.size+ordinary_size],True).decode())
        self.assertNotIn('market-catalog',ordinary);self.assertNotIn('entries',ordinary)
        self.assertEqual(ordinary['market'],FULL['market'])
        self.assertLess(len(raw),500000)
    def test_password_authenticates_all_sections_and_defaults_to_none(self):
        raw,key=files.encode(FULL);self.assertIsNone(key);self.assertFalse(files.inspect(raw)[0])
        protected,_=files.encode(FULL,'curator-test-password');self.assertEqual(files.decode(protected,'curator-test-password')[0],FULL)
        damaged=bytearray(protected);damaged[-20]^=1
        with self.assertRaises(ValueError):files.decode(bytes(damaged),'curator-test-password')
    def test_section_directory_lengths_and_older_magic_are_rejected(self):
        raw,_=files.encode(FULL)
        for at in [0,files.HEADER.size+8,files.HEADER.size+12]:
            damaged=bytearray(raw);damaged[at]^=127;damaged[-32:]=hashlib.sha256(damaged[:-32]).digest()
            with self.assertRaises(ValueError):files.decode(bytes(damaged))
    def test_market_export_import_preserves_every_definition_and_timer(self):
        document=deepcopy(FULL['market-catalog']);document['market']=FULL['market']
        catalog,settings=market_data.from_toml(tomllib.loads(market_data.dumps(document).decode()))
        self.assertEqual(catalog,FULL['market-catalog']);self.assertEqual(settings,FULL['market'])
    def test_shop_or_salvage_edits_keep_the_entire_market_section(self):
        changed=deepcopy(SESSION.model);changed['stock'][0]['quantity']=2
        plan,_=SESSION.plan(changed,SESSION.name)
        saved=files.decode(plan[SESSION.recipe_file])[0]
        self.assertEqual(saved['market-catalog'],FULL['market-catalog']);self.assertEqual(saved['market'],FULL['market'])
        plan,_=SESSION.plan(SESSION.model,SESSION.name,{'shop':False,'salvage':False,'market':True},FULL)
        only=files.decode(plan[SESSION.recipe_file])[0];self.assertNotIn('stock',only);self.assertNotIn('scrap',only)
    def test_creator_has_independent_feature_choices_and_market_controls(self):
        import tkinter as tk,merchant_editor as ui
        root=tk.Tk();root.withdraw()
        try:
            editor=ui.Editor(root,SESSION);root.update_idletasks()
            self.assertEqual(editor.feature_values(),{'shop':True,'salvage':True,'market':True})
            self.assertEqual(len(editor.notebook.tabs()),3)
            for key in ['shop','salvage']:editor.features[key].set(False)
            self.assertEqual(editor.feature_values(),{'shop':False,'salvage':False,'market':True})
            self.assertEqual(editor.market_values()['market-catalog'],FULL['market-catalog'])
        finally:root.destroy()
    def test_backed_up_removals_roll_back_with_other_failed_writes(self):
        root=ARGS.output/'cleanup';mod=root/'mods/Demo';mod.mkdir(parents=True,exist_ok=True)
        old=mod/'old-file';other=mod/'other-file';old.write_bytes(b'old');other.write_bytes(b'before')
        original={old:b'old',other:b'before'}
        real=core.atomic_write
        def fail(path,data):
            if path==other and data==b'after':raise OSError('injected')
            return real(path,data)
        with mock.patch.object(core,'atomic_write',side_effect=fail):
            with self.assertRaises(OSError):core.commit(mod,{old:None,other:b'after'},original,check_running=lambda:[])
        self.assertEqual(old.read_bytes(),b'old');self.assertEqual(other.read_bytes(),b'before')
        backup=core.commit(mod,{old:None,other:b'after'},original,check_running=lambda:[])
        self.assertFalse(old.exists());self.assertEqual(other.read_bytes(),b'after');self.assertEqual((backup/'originals'/old.relative_to(root)).read_bytes(),b'old')
if __name__=='__main__':unittest.main(argv=[sys.argv[0]],verbosity=2)
