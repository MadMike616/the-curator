"""Build independent Scrap panel resources; no game or mod writes."""
from pathlib import Path
import argparse,json
p=argparse.ArgumentParser();p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)

def layout(controller=False):
    return {'type':'Panel','name':'madmike-town-vendor/Scrap','fields':{'priority':12,
        'rect':'$ConsoleLeftPanelRect' if controller else '$LeftPanelRect','anchor':'$LeftPanelAnchor','defaultWidget':'madmike-town-vendor/Grid'},'children':[
        {'type':'ClickCatcherWidget','name':'click_catcher','fields':{'rect':{'x':0,'y':0,'width':1160,'height':1505}}},
        {'type':'ImageWidget','name':'background','fields':{'filename':'PANEL\\d2rloader\\madmike-town-vendor\\scrap_background'}},
        {'type':'InventoryGridWidget','name':'madmike-town-vendor/Grid','fields':{'rect':{'x':91,'y':233},'cellCount':{'x':10,'y':10},'cellSize':'$ItemCellSize','gemSocketFilename':'PANEL\\gemsocket'}},
        {'type':'ButtonWidget','name':'scrap','fields':{'rect':{'x':169,'y':1277},'filename':'PANEL\\Vendors\\RepairAll_Button',
           'hoveredFrame':2,'focusOnMouseOver':False,'tooltipString':'@d2r:MadMikeVendorScrapAll','sound':'cursor_convert_item','onClickMessage':'PanelManager:OpenPanel:MadMikeTownVendorScrapBatch'}},
        {'type':'ButtonWidget','name':'scrap_one','fields':{'rect':{'x':880,'y':1277},'filename':'PANEL\\Vendors\\Repair_Button',
           'hoveredFrame':2,'focusOnMouseOver':False,'tooltipString':'@d2r:MadMikeVendorScrap','sound':'cursor_convert_item','onClickMessage':'PanelManager:OpenPanel:MadMikeTownVendorScrapOne'}},
        {'type':'ButtonWidget','name':'close','fields':{'rect':{'x':1075,'y':9},'filename':'PANEL\\closebtn_4x','hoveredFrame':3,
          'tooltipString':'@d2r:strClose','sound':'cursor_close_window_hd','onClickMessage':'PanelManager:ClosePanel:madmike-town-vendor/Scrap'}}]}
out=['#pragma once','namespace TownVendor::ScrapAssets {']
for name,obj in [('Hd',layout()),('Controller',layout(True))]:
    data=json.dumps(obj,ensure_ascii=False,indent=2)
    (a.output/f'Scrap{name}.json').write_text(data+'\n')
    out.append(f'inline constexpr char {name}[]=R"D2RL_SCRAP({data})D2RL_SCRAP";')
out.append('}');(a.output/'scrap_layouts.h').write_text('\n'.join(out)+'\n')
