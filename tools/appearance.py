"""Stage namespaced HD appearance assets without rebuilding the DLL. MIT, MadMike."""
from pathlib import Path
import json

OWNED='madmike_curator'

def prepare(definition,animations,timelines):
    raw=Path(definition).read_bytes()
    if not 0<len(raw)<=4*1024*1024:raise ValueError('Model definition must be a JSON file smaller than 4 MiB.')
    document=json.loads(raw.decode('utf-8-sig'))
    if not isinstance(document,dict) or document.get('type')!='UnitDefinition' or not isinstance(document.get('entities'),list) or not document['entities']:
        raise ValueError('Choose a complete D2R UnitDefinition JSON, not a mesh or state-machine file.')
    if any(not isinstance(e,dict) or not isinstance(e.get('components',[]),list) for e in document['entities']):raise ValueError('Invalid model entities/components.')
    components=[c for e in document['entities'] for c in e.get('components',[])]
    if any(not isinstance(c,dict) for c in components):raise ValueError('Invalid model component.')
    if not any(c.get('type')=='UnitRootComponent' for c in components) or not any(c.get('type')=='ModelDefinitionComponent' for c in components):
        raise ValueError('The definition needs root and model components.')
    original_name=document.get('name','Custom model');document['name']=OWNED
    contents={'definition':(json.dumps(document,ensure_ascii=False,separators=(',',':'))+'\n').encode('utf-8')}
    for key,path in [('animations',animations),('timelines',timelines)]:
        data=Path(path).read_bytes()
        if not 0<len(data)<=64*1024*1024:raise ValueError('Animation/timeline bundles must be nonempty and smaller than 64 MiB.')
        contents[key]=data
    return original_name,contents

def paths(package,contents):
    result={}
    for branch in ('npc','enemy'):
        base=package/'data/hd/character'/branch
        result[base/(OWNED+'.json')]=contents['definition']
        for key in ('animations','timelines'):result[base/OWNED/'animation'/('combined.'+key)]=contents[key]
        if b'data/hd/character/enemy/madmike_curator/madmike_curator_state_machine.json' in contents['definition']:
            root=Path(defaults()[0]).parent
            result[base/OWNED/(OWNED+'_state_machine.json')]=(root/'curator-state-machine.json').read_bytes()
    return result

def stage(session,definition,animations,timelines):
    name,contents=prepare(definition,animations,timelines)
    pending=paths(session.package,contents)
    for path in pending:
        if path not in session.originals:session.originals[path]=path.read_bytes() if path.is_file() else None
    session.appearance_plan=pending
    return name

def defaults():
    import sys
    if getattr(sys,'frozen',False):root=Path(sys._MEIPASS)/'resources'
    else:
        here=Path(__file__).resolve().parent
        root=here/'resources'
        if not (root/'curator-model.json').is_file():root=here.parent/'resources'
    return root/'curator-model.json',root/'curator-combined.animations',root/'curator-combined.timelines'
