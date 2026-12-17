"""Public edition, full file roundtrips and appearance-plan preservation. MIT, MadMike."""
from pathlib import Path
from copy import deepcopy
from types import SimpleNamespace
import argparse,json,sys,shutil,uuid,tkinter as tk,unittest,tomllib
from contextlib import contextmanager
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
import editor_core as core,recipe_file as files,appearance
parser=argparse.ArgumentParser();parser.add_argument('--mod',type=Path,required=True);parser.add_argument('--output',type=Path,required=True);ARGS=parser.parse_args()
ARGS.output.mkdir(parents=True,exist_ok=True)
SESSION=core.Session(ARGS.mod)
@contextmanager
def case_folder():
    folder=(ARGS.output/('case-'+uuid.uuid4().hex)).resolve();folder.mkdir()
    try:yield folder
    finally:
        assert folder.is_relative_to(ARGS.output.resolve())
        shutil.rmtree(folder)


class PublicCreator(unittest.TestCase):
    def test_one_profile_and_no_ui_selector(self):
        import merchant_editor as ui
        self.assertEqual(core.EDITION,'public');self.assertEqual(core.STOCK_PROFILES,('stock',))
        root=tk.Tk();root.withdraw()
        try:
            app=ui.Editor(root,SESSION);self.assertIsNone(app.profile_box);self.assertEqual(app.profile_key(),'stock')
            self.assertEqual(set(app.model),{'stock','categories','scrap'})
        finally:root.destroy()

    def test_roundtrip_public_file_and_category_contents(self):
        model=deepcopy(SESSION.model);old=model['categories'][0];model['categories'][0]='Example'
        for entry in model['stock']:
            if entry['category']==old:entry['category']='Example'
        book=files.make_book(model,SESSION.catalog,SESSION.name)
        self.assertEqual(set(book),{'recipe-book','features','town-vendor','stock','scrap','recipe-catalog'})
        for password in ('','optional-password-123'):
            raw,_=files.encode(book,password);decoded=files.decode(raw,password or None)[0]
            self.assertEqual(core.model_from(decoded),model)

    def test_other_edition_is_refused(self):
        book=files.make_book(SESSION.model,SESSION.catalog,SESSION.name)
        book['recipe-book']['edition']='incompatible'
        with self.assertRaises(files.FileError):files.validate_book(book)
        book['recipe-book']['edition']='public';book['extra-profile']=[]
        with self.assertRaises(files.FileError):files.validate_book(book)

    def test_unknown_config_sections_are_preserved(self):
        raw=SESSION.originals[SESSION.config]+b'\n[unrelated]\nkeep = true\n'
        changed=core.update_config(raw,SESSION.model)
        self.assertTrue(tomllib.loads(changed.decode('utf-8-sig'))['unrelated']['keep'])

    def test_appearance_stages_only_eight_owned_files(self):
        with case_folder() as folder:
            package=Path(folder)/'mod.mpq';session=SimpleNamespace(package=package,originals={})
            name=appearance.stage(session,*appearance.defaults())
            self.assertEqual(name,'madmike_curator');self.assertEqual(len(session.appearance_plan),8)
            self.assertEqual(set(session.originals),set(session.appearance_plan))
            self.assertTrue(all(v is None for v in session.originals.values()))
            self.assertFalse(any(package.rglob('*')))
            for path,raw in session.appearance_plan.items():
                self.assertTrue(path.is_relative_to(package))
                if path.suffix=='.json':self.assertEqual(json.loads(raw)['name'],'madmike_curator_statemachine' if path.name.endswith('_state_machine.json') else 'madmike_curator')

    def test_appearance_rejects_mesh_and_empty_bundle(self):
        with case_folder() as folder:
            bad=Path(folder)/'bad.json';bad.write_text('{"type":"Mesh"}')
            with self.assertRaises(ValueError):appearance.prepare(bad,*appearance.defaults()[1:])
            empty=Path(folder)/'empty.animations';empty.touch()
            with self.assertRaises(ValueError):appearance.prepare(appearance.defaults()[0],empty,appearance.defaults()[2])

if __name__=='__main__':
    result=unittest.TextTestRunner(verbosity=2).run(unittest.defaultTestLoader.loadTestsFromTestCase(PublicCreator))
    sys.exit(not result.wasSuccessful())
