"""Portable Market layout, model and localization regressions. MIT, MadMike."""
from pathlib import Path
import sys,unittest,json
SOURCE=Path(__file__).resolve().parents[1];sys.path.insert(0,str(SOURCE/'tools'))
import build_market_panel as ui
from market_strings import rows,LANGUAGES
def descendants(node):
    for c in node.get('children',[]):
        yield c
        yield from descendants(c)
class Market(unittest.TestCase):
    def test_comparisons_use_native_translucent_content_fitted_text(self):
        nodes={c['name']:c for c in descendants(ui.layout())}
        for i in range(3):
            card=nodes[f'compare{i}'];self.assertEqual(card['type'],'Widget')
            self.assertFalse(card['fields']['visible']);self.assertFalse(card['fields']['enabled'])
            self.assertTrue(card['fields']['ignoreInputMessages'])
            text=nodes[f'compare_text{i}']['fields']
            self.assertTrue(text['fitToText'])
            self.assertEqual(text['style']['fontFace'],'Exocet')
            self.assertEqual(text['style']['pointSize'],'$TooltipFontSize')
            self.assertEqual(text['style']['options']['newlineHandling'],'standard')
            self.assertEqual(nodes[f'compare_fill{i}']['fields']['color'],[0,0,0,.75])
            for side in ('top','bottom','left','right'):
                self.assertEqual(nodes[f'compare_{side}{i}']['fields']['color'],[.266,.266,.266,1])
            self.assertNotIn(f'compare_border{i}',nodes) # No opaque full-area border behind the translucent fill.
            self.assertTrue(all(c['type'] in ('RectangleWidget','TextBoxWidget') for c in card['children']))

    def test_market_panel_controls_and_rows_fit_their_rendered_bounds(self):
        layout=ui.layout();self.assertEqual(layout['name'],'madmike-town-vendor/Market')
        children=list(descendants(layout));by_name={c['name']:c for c in children};self.assertEqual(len(by_name),len(children))
        for name in ['buy','sell','own','history','watch','secondary','search','quality','ask','action','close','previous','next']:self.assertIn(name,by_name)
        tabs=[by_name[n]['fields']['rect'] for n in ('buy','sell','own','history','watch')]
        self.assertTrue(all(a['x']+a['width']<=b['x'] for a,b in zip(tabs,tabs[1:])))
        self.assertLessEqual(tabs[-1]['x']+tabs[-1]['width'],ui.ROW_X+ui.ROW_W)
        self.assertFalse(any('timer' in n.lower() or 'sort' in n.lower() for n in by_name))
        self.assertNotIn('requests',by_name)
        self.assertGreaterEqual(by_name['watch']['fields']['rect']['width'],400)
        for name in ('buy','sell','own','history','watch'):
            self.assertEqual(by_name[name]['fields']['rect'],by_name[name+'_border']['fields']['rect'])
            self.assertEqual(by_name[name]['fields']['rect'],by_name[name+'_active']['fields']['rect'])
        secondary=by_name['secondary']['fields']['rect']
        self.assertEqual((secondary['width'],secondary['height']),(360,88))
        action=by_name['action']['fields']['rect']
        self.assertEqual(secondary['x'],action['x'])
        self.assertLessEqual(ui.ROW_Y+7*ui.ROW_STEP+ui.ROW_H,action['y'])
        self.assertLess(action['y']+action['height'],secondary['y'])
        self.assertLessEqual(by_name['ask_frame']['fields']['rect']['x']+by_name['ask_frame']['fields']['rect']['width'],secondary['x'])
        selection=by_name['selection']['fields']['rect']
        self.assertLessEqual(selection['x']+selection['width'],action['x'])
        self.assertLess(secondary['y']+secondary['height'],by_name['status']['fields']['rect']['y'])
        for i in range(8):
            box=by_name['row'+str(i)]['fields']['rect'];edge=by_name['edge'+str(i)]['fields']['rect'];self.assertEqual(box,edge)
            self.assertLessEqual(box['x']+box['width'],ui.WIDTH);self.assertLessEqual(box['y']+box['height'],ui.HEIGHT)
            self.assertEqual(by_name['row'+str(i)]['fields']['tooltipStyle'],{'drawBorder':True,'borderColor':'$TooltipBorderColor'})
            selected=by_name['selected'+str(i)]
            self.assertEqual(selected['fields']['rect'],box);self.assertFalse(selected['fields']['visible'])
            self.assertTrue(all(c['type']=='RectangleWidget' for c in selected['children']))
            self.assertGreater(by_name['selection_fill'+str(i)]['fields']['rect']['width'],box['width']*.95)
            self.assertGreater(by_name['selection_fill'+str(i)]['fields']['color'][0],by_name['fill'+str(i)]['fields']['color'][0]*3)
            self.assertLess(layout['children'].index(selected),layout['children'].index(by_name['row'+str(i)]))
            icon=by_name['icon'+str(i)]['fields']['rect'];self.assertEqual(icon,ui.rect(ui.ICON_X,ui.ICON_Y+i*ui.ROW_STEP,ui.ICON_W,ui.ICON_H))
            self.assertLessEqual(box['y'],icon['y']);self.assertLessEqual(icon['y']+icon['height'],box['y']+box['height'])
        self.assertFalse(any(c['type']=='InventoryGridWidget' for c in layout['children']))
        self.assertTrue(all(c['fields']['onClickMessage'].startswith(('PanelManager:OpenPanel:MadMikeCuratorMarket/','PanelManager:ClosePanel:madmike-town-vendor/')) for c in layout['children'] if c['type']=='ButtonWidget'))
        self.assertEqual(by_name['close']['fields']['rect'],{'x':1868,'y':8})
        for name in ('ask','search'):self.assertEqual(by_name[name]['fields']['fontType'],'12ptF')
        self.assertNotIn('onUpdateMessage',by_name['search']['fields']) # Bound by the public widget message service after each open.
        for name in ('action',):self.assertTrue(by_name[name]['fields']['filename'])
        self.assertEqual(by_name['quality']['type'],'DropdownListWidget')
        self.assertEqual(len(by_name['quality']['fields']['states']),12)
        self.assertEqual(by_name['quality']['fields']['states'][-1],'@d2r:MadMikeMarketMiscellaneous')
        for name in ('quality','action'):
            r=by_name[name]['fields']['rect'];self.assertEqual(r['x']+r['width'],ui.ROW_X+ui.ROW_W)
        for name in ('search','ask'):
            r=by_name[name]['fields']['rect'];frame=by_name[name+'_frame']['fields']['rect']
            self.assertIn(by_name[name],layout['children'])
            self.assertFalse(by_name[name]['fields']['fontStyle']['options']['lineWrap'])
            self.assertEqual(by_name[name]['fields']['fontStyle']['alignment']['h'],'left')
            self.assertGreaterEqual(r['x'],frame['x']+30);self.assertLessEqual(r['x']+r['width'],frame['x']+frame['width']-30)
            self.assertNotIn('focus_'+name,by_name) # Native input receives mouse placement directly.
        self.assertEqual(by_name['payment']['fields']['rect'],by_name['ask']['fields']['rect'])
        self.assertIn('pager_frame',by_name);self.assertLessEqual(by_name['hint']['fields']['rect']['y']+by_name['hint']['fields']['rect']['height'],1555)
        for name in ('buy_active','sell_active','own_active','history_active','watch_active'):
            self.assertEqual(by_name[name]['type'],'RectangleWidget')
        self.assertEqual(by_name['name0_unique']['fields']['style']['fontColor'],'$FontColorGold')
        self.assertTrue(by_name['previous']['fields']['filename'].endswith('Stash_LeftArrow'));self.assertTrue(by_name['next']['fields']['filename'].endswith('Stash_RightArrow'))
        pager=by_name['pager_frame']['fields']['rect'];self.assertLess(pager['y']+pager['height']*pager['scale'],by_name['ask_frame']['fields']['rect']['y']-10)

    def test_default_model_has_no_dark_wanderer_music_loop(self):
        graph=(SOURCE/'resources/curator-state-machine.json').read_text(encoding='utf-8')
        model=(SOURCE/'resources/curator-model.json').read_text(encoding='utf-8')
        timeline=(SOURCE/'resources/curator-combined.timelines').read_text(encoding='utf-8')
        self.assertNotIn('dark_wanderer_loop_hd',graph)
        self.assertNotIn('darkwanderer_loop_hd',timeline)
        self.assertNotIn('darkwanderer_moan',timeline)
        self.assertNotIn('darkwanderer_laugh',timeline)
        self.assertNotIn('npc_ghost_wings',timeline)
        self.assertEqual(json.loads(graph)['name'],'madmike_curator_statemachine')
        self.assertEqual(json.loads(timeline)['name'],'madmike_curator_timelines')
        self.assertIn('madmike_curator_state_machine.json',model)
        self.assertNotIn('darkwanderer/animation/',graph)
        self.assertIn('madmike_curator/animation/neutral.animation',graph)
        self.assertIn('npc_leather_footstep_foley1',timeline)
        sound_ids=[p['value'] for t in json.loads(timeline)['timelines'].values() for e in t.get('animationEvents',[]) for p in e.get('eventParams',[]) if p.get('parameterName')=='id']
        self.assertEqual(set(sound_ids),{'npc_leather_footstep_foley1'})
        self.assertFalse(json.loads(timeline)['timelines']['neutral']['animationEvents'])

    def test_all_market_strings_cover_thirteen_languages(self):
        strings=rows();self.assertEqual(len(strings),107);self.assertEqual(len({r['Key'] for r in strings}),107)
        self.assertIn('MadMikeMarketRandomJewels',{r['Key'] for r in strings})
        for row in strings:self.assertTrue(all(isinstance(row.get(lang),str) and row[lang] for lang in LANGUAGES))
        notice=next(r for r in strings if r['Key']=='MadMikeMarketSaleNotification')
        for lang in LANGUAGES:
            self.assertEqual(notice[lang].count('{item}'),1)
            self.assertLess(len(notice[lang].replace('{item}','').encode('utf-8')),256)
        for suffix,placeholders in [('WatchNotification',('{item}','{count}')),('MissingPayment',('{items}',)),('MissingRequest',('{items}',))]:
            value=next(r for r in strings if r['Key']=='MadMikeMarket'+suffix)
            for lang in LANGUAGES:
                for token in placeholders:self.assertEqual(value[lang].count(token),1)
        root=ui.layout()
        for c in root['children']:
            value=c['fields'].get('text','')
            if value.startswith('@d2r:MadMikeMarket'):self.assertIn(value[5:],{r['Key'] for r in strings})

if __name__=='__main__':unittest.main(verbosity=2)
