"""Unified recipe order, grouped reward editing and legacy preservation. MIT, MadMike."""
from pathlib import Path
from copy import deepcopy
from types import SimpleNamespace
import sys,tkinter as tk,tomllib,unittest
from unittest.mock import patch
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
import editor_core as core,recipe_file,lottery,merchant_editor as ui

class UnifiedSalvage(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.book=recipe_file.read(SOURCE/'presets/base.curator')[0];cls.catalog=recipe_file.validate_book(cls.book)
        cls.legacy=deepcopy(cls.book);rule=cls.legacy['scrap']['rules'][-1]
        rewards=deepcopy(rule['rewards']);rewards['failure_chance_percent']=rule['failure_chance_percent']
        cls.legacy['scrap']={'enabled':True,'rules':[],'lottery':rewards}
    def test_alternate_gold_price_survives_creator_and_metadata_preservation(self):
        model=core.model_from(self.book);model['alternate_gold_price']=1
        features={'shop':True,'salvage':True,'market':False}
        book=recipe_file.make_book(model,self.catalog,'Example',features=features)
        self.assertEqual(core.model_from(recipe_file.decode(recipe_file.encode(book)[0])[0]),model)
        raw=b'[town-vendor]\nenabled=true\nfuture="keep"\n[iht]\nexclude=true\n[other]\nsetting=4\n'
        changed=core.update_config(raw,model);doc=tomllib.loads(changed.decode())
        self.assertEqual(doc['town-vendor']['alternate_gold_price'],1);self.assertEqual(doc['other'],{'setting':4});self.assertEqual(doc['iht'],{'exclude':True})
        model['alternate_gold_price']=0;zero=core.update_config(changed,model)
        self.assertEqual(core.model_from(tomllib.loads(zero.decode())),model)
        compact=tomllib.loads(core.compact_config(changed).decode());self.assertNotIn('alternate_gold_price',compact['town-vendor']);self.assertEqual(compact['town-vendor']['future'],'keep')
        for value in (-1,2000000001,1.5,True,'1'):
            model['alternate_gold_price']=value
            with self.assertRaises(ValueError):core.validate(model,self.catalog)

    def test_legacy_rewards_keep_probabilities_and_become_last_recipe(self):
        original=self.legacy['scrap'];normalized=core.unified_salvage(original)
        self.assertNotIn('lottery',normalized);self.assertEqual(original,self.legacy['scrap'])
        last=normalized['rules'][-1];self.assertEqual(last['qualities'],[5,7]);self.assertEqual(last['failure_chance_percent'],30)
        effective=deepcopy(last['rewards']);effective['failure_chance_percent']=last['failure_chance_percent']
        self.assertEqual(lottery.outcomes(effective),lottery.outcomes(original['lottery']))
    def test_order_and_named_filters_survive_export(self):
        model=core.model_from(self.book);model['scrap']=core.unified_salvage(model['scrap'])
        special={'id':'Specific unique','uniques':['The Hand of Broc'],'qualities':[7],'outputs':[{'code':'r01','quality':2,'record_key':'x'}]}
        model['scrap']['rules'].insert(0,special)
        with self.assertRaises(ValueError):core.validate(model,self.catalog)
        special['outputs'][0].pop('record_key');core.validate(model,self.catalog)
        encoded=core.render_owned(model,'\n');parsed=tomllib.loads(encoded)
        self.assertEqual(parsed['scrap'],model['scrap'])
        book=recipe_file.make_book(model,self.catalog,'Example',features={'shop':False,'salvage':True,'market':False})
        self.assertEqual(recipe_file.decode(recipe_file.encode(book)[0])[0]['scrap'],model['scrap'])
    def test_editor_shows_existing_rewards_and_preserves_order_when_copied(self):
        session=SimpleNamespace(model=core.model_from(self.legacy),catalog=self.catalog,name='Example',mod=Path('Example'),document=self.legacy)
        root=tk.Tk();root.withdraw()
        try:
            app=ui.Editor(root,session);root.update_idletasks()
            self.assertEqual(app.notebook.tab(app.scrap_tab,'text').strip(),'Salvage')
            self.assertEqual(len(app.rule_view.get_children()),1);self.assertIsNotNone(app.pooled_editor)
            self.assertGreater(len(app.pooled_editor.nodes),600)
            original=deepcopy(app.model);app.store_rule();self.assertEqual(app.model,original)
            app.pooled_editor.failure.set('0');app.rule_vars['failure_chance_percent'].set('25');app.store_rule()
            self.assertEqual(app.model['scrap']['rules'][0]['failure_chance_percent'],25)
            app.alternate_price.set('1');app.store_rule();self.assertEqual(app.model['alternate_gold_price'],1)
            app.alternate_price.set('bad')
            with self.assertRaises(ValueError):app.store_rule()
            app.alternate_price.set('1')
            app.copy_rule();self.assertEqual(len(app.rules),2);self.assertEqual(app.selected_rule,1)
            app.move_rule(-1);self.assertEqual(app.selected_rule,0);self.assertEqual(app.rules[0]['id'],'Copied recipe 1')
            app.add_rule();self.assertEqual(app.selected_rule,0);self.assertEqual(len(app.rules),3)
            app.draft_uniques=['The Hand of Broc'];app.rule_vars['id'].set('Specific unique');app.store_rule()
            self.assertEqual(app.rules[0]['uniques'],['The Hand of Broc'])
            app.refresh_rules(1);app.store_rule();self.assertEqual(app.rules[0]['id'],'Specific unique')
        finally:root.destroy()

if __name__=='__main__':unittest.main(verbosity=2)
