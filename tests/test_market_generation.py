"""Independent active-table audit and adversarial requests. MIT, MadMike."""
from pathlib import Path
from copy import deepcopy
import os,sys,tomllib,unittest
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
from market_generation import Rules
from audit_market_generation import audit
PACKAGE=os.environ.get('CURATOR_TEST_PACKAGE')
@unittest.skipUnless(PACKAGE,'Set CURATOR_TEST_PACKAGE to the matching extracted base-game folder containing data/.')
class GenerationTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.package=Path(PACKAGE);cls.rules=Rules(cls.package)
        cls.catalog=tomllib.loads((SOURCE/'resources/market-catalog.toml').read_text(encoding='utf-8'));cls.entries={e['id']:e for e in cls.catalog['entries']}
    def test_entire_current_catalog(self):
        result=audit(self.package,SOURCE/'resources/market-catalog.toml')
        self.assertEqual((result['entries'],result['invalid_offers']),(len(self.entries),0))
        self.assertGreater(result['offered'],8000)
    def test_valid_level_and_impossible_elite_affix(self):
        # A separate rule fixture supplies a maximum-level affix, including in
        # base tables where no shipped priced template needs level correction.
        rules=deepcopy(self.rules)
        low=deepcopy(next(e for e in self.entries.values() if e['offerable'] and e['quality']==4 and e['prefixes']))
        low.update(code='cap',prefixes=low['prefixes'][:1],suffixes=[],sockets=0,ethereal=False,level=33)
        affix=rules.prefix[low['prefixes'][0]-len(rules.suffix)-1];affix['level']='1';affix['maxlevel']='50';affix['classspecific']=''
        for i in range(1,8):affix['itype'+str(i)]='helm' if i==1 else ''
        for i in range(1,6):affix['etype'+str(i)]=''
        self.assertEqual(rules.reasons(low),[])
        low['level']=99;self.assertIn('affix_level',rules.reasons(low))
        elite=deepcopy(self.entries['magic:7cr:suffix:737'])
        self.assertFalse(elite['offerable']);self.assertTrue(all('affix_level' in self.rules.reasons(dict(elite,level=level)) for level in range(1,100)))
    def test_socket_and_named_constraints(self):
        orb=self.entries['base:ob1:4:noneth'];self.assertFalse(orb['offerable']);self.assertIn('socket_capacity',self.rules.reasons(orb))
        named=deepcopy(next(e for e in self.entries.values() if e['offerable'] and e['quality']==5))
        self.assertEqual(self.rules.reasons(named),[]);named['record_key']+='wrong';self.assertIn('named_mapping',self.rules.reasons(named))
    def test_duplicate_groups_and_quality_constraints(self):
        magic=deepcopy(next(e for e in self.entries.values() if e['offerable'] and e['quality']==4 and e['prefixes']))
        magic['quality']=6;magic['prefixes']*=2;self.assertIn('duplicate_affix_group',self.rules.reasons(magic))
        magic.update(code='r01');self.assertIn('quality_item_type',self.rules.reasons(magic))
if __name__=='__main__':unittest.main(verbosity=2)
