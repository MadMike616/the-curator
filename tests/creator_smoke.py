"""Read-only Creator smoke test; never commits a plan. MIT, MadMike."""
import sys,argparse,json
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tools"))
import editor_core as core
def smoke(mod,report):
    import tkinter as tk
    from copy import deepcopy
    import merchant_editor as ui,recipe_file as files,appearance
    session=core.Session(mod)
    root=tk.Tk();root.withdraw()
    try:
        editor=ui.Editor(root,session);root.update_idletasks()
        assert bool(editor.profile_box)==(len(core.STOCK_PROFILES)>1)
        for profile in core.STOCK_PROFILES:
            editor.profile.set(core.PROFILE_NAMES[profile]);editor.refresh_stock()
            assert len(editor.stock_view.get_children())==len(session.model[profile])
        book=files.make_book(session.model,session.catalog,session.name,extras=session.recipe_book)
        for password in ('','smoke-test-password'):
            raw,_=files.encode(book,password)
            assert files.decode(raw,password or None)[0]==book
        candidate=deepcopy(session.model);candidate['categories'][0]='Example category'
        for profile in core.STOCK_PROFILES:
            for entry in candidate[profile]:
                if entry['category']==session.model['categories'][0]:entry['category']='Example category'
        core.validate(candidate,session.catalog)
        appearance.stage(session,*appearance.defaults())
        plan,_=session.plan(session.model,session.name)
        assert len(session.appearance_plan)==8 and set(session.appearance_plan)<=set(plan)
        result={'edition':core.EDITION,'profiles':list(core.STOCK_PROFILES),'profile_selector':bool(editor.profile_box),
                'stock_counts':{p:len(session.model[p]) for p in core.STOCK_PROFILES},'catalog_items':len(session.catalog),
                'password_and_no_password_roundtrips':True,'bundled_default_appearance':True,'frozen':bool(getattr(sys,'frozen',False))}
    finally:root.destroy()
    report.write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')


if __name__=="__main__":
 p=argparse.ArgumentParser();p.add_argument("--mod",type=Path,required=True);p.add_argument("--report",type=Path,required=True);a=p.parse_args();smoke(a.mod,a.report)
