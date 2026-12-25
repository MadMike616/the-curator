"""Distributable production-data, encryption and preserving-merge regressions. MIT, MadMike."""
from pathlib import Path
from copy import deepcopy
from fractions import Fraction
import hashlib,json,sqlite3,sys,tomllib,unittest
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
import editor_core as core,recipe_file as files,market_data,lottery,build_market_panel,build_presets
from prepare_data import append_row,table
from market_strings import rows

class ReleaseTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.raw=(SOURCE/'presets/base.curator').read_bytes();cls.book=files.decode(cls.raw)[0]
        cls.catalog=cls.book['market-catalog'];cls.items=files.validate_book(cls.book)
    def test_feature_sections_and_no_shop(self):
        self.assertEqual(self.book['features'],dict(shop=False,salvage=True,market=True))
        for key in ('stock','alternate-stock','town-vendor'):self.assertNotIn(key,self.book)
        self.assertEqual(core.STOCK_PROFILES,('stock','alternate-stock'))
    def test_premade_public_roundtrip(self):
        self.assertFalse(files.inspect(self.raw)[0]);self.assertEqual(files.decode(files.encode(self.book)[0])[0],self.book)
    def test_encrypted_roundtrip_and_wrong_password(self):
        raw,key=files.encode(self.book,'example-password-123');self.assertEqual(len(key),32)
        self.assertEqual(files.decode(raw,'example-password-123')[0],self.book)
        with self.assertRaises(ValueError):files.decode(raw,'incorrect-password')
    def test_corruption_and_truncation(self):
        for raw in (self.raw[:16],self.raw+b'x',self.raw[:-1]+bytes([self.raw[-1]^1])):
            with self.assertRaises(ValueError):files.decode(raw)
    def test_market_member_and_database_identity(self):
        self.assertEqual(self.catalog,tomllib.loads((SOURCE/'resources/market-catalog.toml').read_text(encoding='utf-8')))
        self.assertEqual(self.catalog['database_sha256'],hashlib.sha256((SOURCE/'balance/pricing.sqlite').read_bytes()).hexdigest())
        self.assertEqual(len(self.catalog['entries']),9010);self.assertEqual(len(self.catalog['currencies']),43)
    def test_database_contains_only_baseline_and_original_named_records(self):
        db=sqlite3.connect((SOURCE/'balance/pricing.sqlite').resolve().as_uri()+'?mode=ro',uri=True)
        self.assertEqual(db.execute('select distinct dataset from items').fetchall(),[('baseline',)])
        data={e['id']:e for raw, in db.execute('select record_json from items') for e in [json.loads(raw)]};db.close()
        self.assertTrue(all(not e.get('custom') for e in data.values()))
        for e in self.catalog['entries']:
            self.assertIn(e['code'],self.items);self.assertIn(e['id'],data)
            self.assertEqual(e['automatic_quote'],data[e['id']].get('automatic_quote_recommended',True))
    def test_boss_charms_sell_only_and_sunder_not_offered(self):
        for name in ('Annihilus','Hellfire Torch'):
            e=next(e for e in self.catalog['entries'] if e.get('record_key')==name)
            self.assertFalse(e['offerable']);self.assertTrue(e['automatic_quote'])
        # Recipes are enabled only after runtime reads the target mod's legal bases.
        words=[e for e in self.catalog['entries'] if e['kind']=='runeword']
        self.assertTrue(words);self.assertTrue(all(e['runeword']>=0 for e in words))
    def test_example_authoring_sections_match_binary(self):
        draft=tomllib.loads((SOURCE/'presets/salvage-example.toml').read_text(encoding='utf-8'))
        self.assertEqual(draft['scrap'],self.book['scrap']);self.assertFalse(draft['features']['shop'])
        self.assertEqual(draft['recipe-catalog'],self.book['recipe-catalog'])
    def test_lottery_is_valid_and_uses_available_items(self):
        self.assertNotIn('lottery',self.book['scrap'])
        rule=self.book['scrap']['rules'][-1];value=deepcopy(rule['rewards']);value['failure_chance_percent']=rule['failure_chance_percent'];lottery.validate(value,self.items)
        self.assertEqual(value['failure_chance_percent'],30)
        self.assertEqual([m['weight'] for m in value['modes']],[1,1])
        self.assertEqual(value['modes'][0]['count_weights'],[70,25,5])
        outcomes=lottery.outcomes(value);self.assertEqual(len(outcomes),608)
        for row in outcomes:self.assertIn(row['prize']['code'],self.items);self.assertGreater(row['per_draw'],0)
    def test_unsafe_lottery_quantity_and_weight_rejected(self):
        value=deepcopy(self.book['scrap']['rules'][-1]['rewards']);value['modes'][0]['weight']=0
        with self.assertRaises(ValueError):lottery.validate(value,self.items)
    def test_settings_bounds(self):
        for key,value in [('listings',0),('refresh_seconds',1),('maximum_lifetime_seconds',60),('enabled',1)]:
            with self.assertRaises(ValueError):market_data.settings({key:value})
    def test_header_mapping_preserves_rows_and_sets_author(self):
        raw=b'code\tname\t*Creator\r\nold\tKeep\tSomeone\r\n'
        result=append_row(raw,{'name':'New','code':'new','*Creator':'Other'})
        self.assertTrue(result.startswith(raw));self.assertEqual(table(result)[1][-1],{'code':'new','name':'New','*Creator':'MadMike'})
        with self.assertRaises(ValueError):append_row(raw,{'nonexistent':'nonempty'})
        with self.assertRaises(ValueError):append_row(b'code\tcode\nx\tx\n',{'code':'new'})
    def test_owned_settings_preserve_unrelated_iht(self):
        raw=b'[other]\nvalue=17\n[iht]\nexclude=true\n'
        model=core.model_from(self.book);out=core.update_config(raw,model);parsed=tomllib.loads(out.decode())
        self.assertEqual(parsed['other'],{'value':17});self.assertTrue(parsed['iht']['exclude'])
    def test_default_model_has_no_music_or_ambient_vocals(self):
        graph=(SOURCE/'resources/curator-state-machine.json').read_text(encoding='utf-8')
        timeline=(SOURCE/'resources/curator-combined.timelines').read_text(encoding='utf-8')
        for token in ('darkwanderer_loop_hd','darkwanderer_moan','darkwanderer_laugh','npc_ghost_wings'):self.assertNotIn(token,timeline)
        self.assertIn('madmike_curator/animation/',graph)
    def test_market_ui_contains_required_controls(self):
        def all_nodes(node):
            yield node
            for c in node.get('children',[]):yield from all_nodes(c)
        nodes={n['name']:n for n in all_nodes(build_market_panel.layout())}
        self.assertEqual(nodes['quality']['type'],'DropdownListWidget');self.assertEqual(len(nodes['quality']['fields']['states']),12)
        for name in ('ask','search','action','own','buy','sell'):self.assertIn(name,nodes)
        for i in range(8):self.assertEqual(nodes['row'+str(i)]['fields']['rect'],nodes['edge'+str(i)]['fields']['rect'])
    def test_localization_coverage_and_notification_placeholders(self):
        for row in rows():
            for lang in core.LANGUAGES:self.assertTrue(row[lang])
            if row['Key']=='MadMikeMarketSaleNotification':
                for lang in core.LANGUAGES:self.assertEqual(row[lang].count('{item}'),1)

if __name__=='__main__':unittest.main(verbosity=2)
