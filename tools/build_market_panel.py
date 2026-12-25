"""Build Market's native D2R widget layout. MIT, MadMike."""
from pathlib import Path
import argparse,json

# FrontEndOptionsBG: ChroniclePanel's canvas and close position.
WIDTH,HEIGHT=1950,1630
ROW_X,ROW_Y,ROW_W,ROW_H,ROW_STEP=95,365,1760,108,116
ICON_X,ICON_Y,ICON_W,ICON_H=115,371,96,96
PREFIX='MadMikeCuratorMarket/'
def rect(x,y,w,h):return {'x':x,'y':y,'width':w,'height':h}
def text(name,x,y,w,h,key='',size='$MediumFontSize',color='$FontColorWhite',align='left'):
    return {'type':'TextBoxWidget','name':name,'fields':{'rect':rect(x,y,w,h),'text':key,'style':{'pointSize':size,'fontColor':color,'alignment':{'h':align,'v':'center'},'options':{'lineWrap':False}},'truncateWithEllipsis':True}}
def box(name,x,y,w,h,color):return {'type':'RectangleWidget','name':name,'fields':{'rect':rect(x,y,w,h),'color':color}}
def button(name,x,y,w,h,action,sprite=''):
    return {'type':'ButtonWidget','name':name,'fields':{'rect':rect(x,y,w,h),'filename':sprite,'normalFrame':0,'pressedFrame':1,'disabledFrame':2 if 'FrontEnd' in sprite else 0,'hoveredFrame':3 if 'FrontEnd' in sprite else 1,'focusOnMouseOver':False,'sound':'cursor_menu_select_hd','onClickMessage':'PanelManager:OpenPanel:'+PREFIX+action}}
def input_box(name,x,y,w,key,maximum,action=None):
    fields={'rect':rect(x+30,y+8,w-60,65),'backgroundColor':'$FontColorTransparent','maxStringLength':maximum,'imeEnabled':True,
        'canInsertNewlines':False,'padding':{'left':0,'top':0,'right':0,'bottom':0},'leftCursorPadding':0,
        'fontType':'12ptF','fontStyle':{'fontFace':'BlizzardGlobal','fontColor':'$FontColorWhite','pointSize':'$MediumLargeFontSize','options':{'lineWrap':False},'alignment':{'h':'left','v':'center'}},
        'hint':{'text':'@d2r:MadMikeMarket'+key,'style':{'fontFace':'BlizzardGlobal','pointSize':'$MediumFontSize','fontColor':{'a':120}}}}
    return [{'type':'GrowableImageWidget','name':name+'_frame','fields':{'rect':rect(x,y,w,82),'filename':'PANEL\\Chronicle\\Chronicle_InputBox_Center','leftCap/filename':'PANEL\\Chronicle\\Chronicle_InputBox_Left','rightCap/filename':'PANEL\\Chronicle\\Chronicle_InputBox_Right'}},
        {'type':'InputTextBoxWidget','name':name,'fields':fields}]

def comparison(index):
    # Native TextBoxWidget fitToText supplies the actual game font metrics. Keep
    # these display-only children inactive so they cannot steal the hovered row.
    return {'type':'Widget','name':f'compare{index}','fields':{
        'rect':rect(-16000,-16000,0,0),'visible':False,'enabled':False,'ignoreInputMessages':True},'children':[
        # Border edges must not fill behind the translucent center.
        *[box(f'compare_{side}{index}',0,0,0,0,[.266,.266,.266,1]) for side in ('top','bottom','left','right')],
        box(f'compare_fill{index}',1,1,0,0,[0,0,0,.75]),
        {'type':'TextBoxWidget','name':f'compare_text{index}','fields':{
            'rect':rect(20,12,0,0),'enabled':False,'text':'','fitToText':True,
            'style':{'fontFace':'Exocet','fontColor':'$FontColorWhite','pointSize':'$TooltipFontSize',
                'alignment':{'h':'center','v':'top'},'options':{'lineWrap':False,'pipeCharacterBehavior':'handle','newlineHandling':'standard'}}}}]}
def layout():
    children=[{'type':'ClickCatcherWidget','name':'catcher','fields':{'rect':rect(0,0,WIDTH,HEIGHT)}},
        {'type':'ImageWidget','name':'frame','fields':{'filename':'PANEL\\Options\\FrontEndOptionsBG'}},
        text('title',100,45,1750,103,'@d2r:MadMikeMarket',size='$LargeFontSize',color='$FontColorGold',align='center'),
        {'type':'ButtonWidget','name':'close','fields':{'rect':{'x':1868,'y':8},'filename':'PANEL\\closebtn_4x','hoveredFrame':3,'tooltipString':'@d2r:strClose','onClickMessage':'PanelManager:ClosePanel:madmike-town-vendor/Market','sound':'cursor_close_window_hd'}}]
    tabs=[('buy','Buy','Buy',249),('sell','Sell','Sell',249),('own','MyListings','Own',249),('history','History','History',249),('watch','SavedSearches','Watch',440)]
    x=95
    for name,key,action,width in tabs:
        # Fixed-size native tab sprites do not stretch with the hitbox. Explicit
        # frames keep the full localized label, visible bounds and hitbox aligned.
        active=box(name+'_active',x,175,width,75,[.72,.57,.30,1])
        active['fields']['visible']=False
        children +=[box(name+'_border',x,175,width,75,[.32,.30,.25,1]),active,
            box(name+'_fill',x+2,177,width-4,71,[.045,.043,.039,.96]),
            button(name,x,175,width,75,action),
            text(name+'_label',x+8,175,width-16,75,'@d2r:MadMikeMarket'+key,size=26,color='$FontColorGold',align='center')]
        x+=width+15
    children +=[text('mode',1450,105,405,45,'',size='$SmallFontSize',color='$FontColorMoreLightGray',align='right')]
    children +=input_box('search',95,265,1135,'Search',64,'Search')
    # Native SDK dropdown: its own text and expanded list share the hitbox.
    children +=[{'type':'DropdownListWidget','name':'quality','fields':{
        'rect':rect(1245,265,610,82),
        'background':{'rect':rect(0,0,610,82),'filename':'PANEL/DropdownButton_Large_Center','leftCap/filename':'PANEL/DropdownButton_Large_Left','rightCap/filename':'PANEL/DropdownButton_Large_Right'},
        'pressedFrame':1,'disabledFrame':2,'hoveredFrame':3,
        'states':['@d2r:MadMikeMarket'+key for key in ['All','Inferior','Normal','Superior','Magic','Set','Rare','Unique','Crafted','Runeword','Runes','Miscellaneous']],
        'text/rect':{'scale':1},'text/anchor':{'x':0,'y':0},'textMargin':{'left':24,'right':100},
        'text/style':{'fontFace':'Exocet','fontColor':'$FontColorLightGold','pointSize':28,'alignment':{'h':'center','v':'center'},'options':{'lineWrap':False}},
        'text/truncateWithEllipsis':True,'textColor':'$FontColorLightGold'}}]
    for i in range(8):
        y=ROW_Y+i*ROW_STEP
        children +=[box(f'edge{i}',ROW_X,y,ROW_W,ROW_H,[.32,.30,.25,1]),box(f'fill{i}',ROW_X+2,y+2,ROW_W-4,ROW_H-4,[.045,.043,.039,.92]),
            {'type':'Widget','name':f'selected{i}','fields':{'rect':rect(ROW_X,y,ROW_W,ROW_H),'visible':False},'children':[
                box(f'selection_border{i}',3,3,ROW_W-6,ROW_H-6,[.78,.63,.36,1]),
                box(f'selection_fill{i}',7,7,ROW_W-14,ROW_H-14,[.16,.125,.075,1]),
                box(f'selection_mark{i}',3,3,7,ROW_H-6,[.95,.78,.42,1])]},
            {'type':'ImageWidget','name':f'icon{i}','fields':{'rect':rect(ICON_X,ICON_Y+i*ROW_STEP,ICON_W,ICON_H)}},
            *[text(f'name{i}'+suffix,235,y+6,1000,50,size='$MediumLargeFontSize',color=color) for suffix,color in [('', '$FontColorWhite'),('_magic','$FontColorBlue'),('_rare','$FontColorYellow'),('_set','$FontColorGreen'),('_unique','$FontColorGold'),('_crafted','$FontColorOrange'),('_gray',{'r':128,'g':128,'b':128,'a':255}),('_red','$FontColorRed')]],
            text(f'condition{i}',235,y+55,1000,43,color='$FontColorMoreLightGray'),
            text(f'price{i}',1240,y+6,585,50,color='$FontColorGold',align='right'),text(f'state{i}',1240,y+55,585,43,color='$FontColorMoreLightGray',align='right'),
            button(f'row{i}',ROW_X,y,ROW_W,ROW_H,f'Row/{i}')]
        children[-1]['fields']['tooltipStyle']={'drawBorder':True,'borderColor':'$TooltipBorderColor'}
        # Status borders remain visible outside the inset selection frame.
        for status,color in [('sold',[.12,.65,.25,1]),('expired',[.8,.15,.12,1])]:
            edge=box(f'edge{i}_{status}',ROW_X,y,ROW_W,ROW_H,color)
            edge['fields']['visible']=False
            children.insert(next(n for n,c in enumerate(children) if c['name']==f'fill{i}'),edge)
    previous=button('previous',-1,12,64,64,'Previous','PANEL\\Stash\\Stash_LeftArrow')
    next_button=button('next',357,12,64,64,'Next','PANEL\\Stash\\Stash_RightArrow')
    for arrow in (previous,next_button):arrow['fields'].update(normalFrame=0,pressedFrame=2,hoveredFrame=1,disabledFrame=3)
    pager={'type':'ImageWidget','name':'pager_frame','fields':{'rect':dict(rect(95,1295,420,93),scale=.75),'filename':'PANEL\\Stash\\Stash_PageNavigation'},
        'children':[previous,text('page',95,13,230,64,'',size='$MediumLargeFontSize',color='$FontColorGold',align='center'),next_button]}
    children +=[pager,
        button('secondary',1495,1384,360,88,'Secondary','FrontEnd\\HD\\Final\\FrontEnd_ButtonSmall'),
        text('secondary_label',1527,1384,296,88,'',size=24,color='$FontColorGold',align='center'),
        text('selection',435,1310,1015,65,'',color='$FontColorGold'),
        text('ask_label',95,1379,240,82,'@d2r:MadMikeMarketAsk',color='$FontColorGold')]
    children +=input_box('ask',350,1380,1100,'Example',256)
    children +=[text('payment',380,1388,1040,65,'',size='$MediumLargeFontSize')]
    children +=[button('action',1495,1288,360,88,'Action','FrontEnd\\HD\\Final\\FrontEnd_ButtonSmall'),text('action_label',1527,1288,296,88,'@d2r:MadMikeMarketBuy',size=26,color='$FontColorGold',align='center'),
        text('status',95,1480,1760,36,'@d2r:MadMikeMarketLoading',color='$FontColorMoreLightGray'),text('hint',95,1520,1760,30,'@d2r:MadMikeMarketHint',size='$SmallFontSize',color='$FontColorMoreLightGray')]
    children +=[comparison(i) for i in range(3)]
    return {'type':'Panel','name':'madmike-town-vendor/Market','fields':{'priority':14,'rect':rect(0,0,WIDTH,HEIGHT),'anchor':'$LeftPanelAnchor','defaultWidget':'search'},'children':children}
def main():
    p=argparse.ArgumentParser();p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
    data=json.dumps(layout(),ensure_ascii=False,indent=2);(a.output/'MarketHD.json').write_text(data+'\n',encoding='utf-8')
    geometry=f'inline constexpr int IconX={ICON_X},IconY={ICON_Y},IconWidth={ICON_W},IconHeight={ICON_H},RowStep={ROW_STEP};'
    (a.output/'market_layouts.h').write_text('#pragma once\nnamespace TownVendor::MarketAssets {'+geometry+'inline constexpr char Hd[]=R"D2RL_MARKET('+data+')D2RL_MARKET";}\n',encoding='utf-8')
if __name__=='__main__':main()

