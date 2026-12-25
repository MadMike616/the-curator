"""Custom Town Merchant/Salvager recipe files. Windows stdlib only. MIT, MadMike."""
from __future__ import annotations
from copy import deepcopy
from datetime import datetime,timezone
from pathlib import Path
import ctypes as C
import hashlib,hmac,secrets,struct,tomllib
import editor_core as core

EXT='.curator'
RELATIVE=Path('d2rloader/config/custom-town-merchant-salvager/shop-and-salvage'+EXT)
MAGIC=b'CURATOR1';KEY_MAGIC=b'CTMSKEY1'
HEADER=struct.Struct('<8sBBHI16s12sI')
PARTS=struct.Struct('<8sII');PART_MAGIC=b'CURPART1'
ROUNDS=600_000;MAX_FILE=8*1024*1024;MAX_PLAIN=16*1024*1024
class PasswordRequired(ValueError):pass
class FileError(ValueError):pass
class Blob(C.Structure):_fields_=[('size',C.c_uint32),('data',C.c_void_p)]
class Auth(C.Structure):
    _fields_=[('size',C.c_uint32),('version',C.c_uint32),('nonce',C.c_void_p),('nonce_size',C.c_uint32),
      ('aad',C.c_void_p),('aad_size',C.c_uint32),('tag',C.c_void_p),('tag_size',C.c_uint32),
      ('mac',C.c_void_p),('mac_size',C.c_uint32),('aad_count',C.c_uint32),('data_count',C.c_uint64),('flags',C.c_uint32)]
def dll(name):return C.WinDLL(name,use_last_error=True,winmode=0x800)
def bind(lib,name,args,result=C.c_int32):
    f=getattr(lib,name);f.argtypes=args;f.restype=result;return f
def check(status):
    if status<0:raise FileError('Incorrect password, damaged recipe file, or Windows cryptography failure.')
def aes(data,key,nonce,aad,tag=None):
    lib=dll('bcrypt.dll');ptr=C.c_void_p;u=C.c_uint32
    open_alg=bind(lib,'BCryptOpenAlgorithmProvider',[C.POINTER(ptr),C.c_wchar_p,C.c_wchar_p,u])
    set_prop=bind(lib,'BCryptSetProperty',[ptr,C.c_wchar_p,ptr,u,u])
    make_key=bind(lib,'BCryptGenerateSymmetricKey',[ptr,C.POINTER(ptr),ptr,u,ptr,u,u])
    crypt=bind(lib,'BCryptDecrypt' if tag is not None else 'BCryptEncrypt',[ptr,ptr,u,ptr,ptr,u,ptr,u,C.POINTER(u),u])
    destroy=bind(lib,'BCryptDestroyKey',[ptr]);close=bind(lib,'BCryptCloseAlgorithmProvider',[ptr,u])
    algorithm=ptr();handle=ptr();secret=C.create_string_buffer(key);out=C.create_string_buffer(max(1,len(data)))
    source=C.create_string_buffer(data);n=C.create_string_buffer(nonce);a=C.create_string_buffer(aad);t=C.create_string_buffer(tag or bytes(16),16)
    try:
        check(open_alg(C.byref(algorithm),'AES',None,0));mode=C.create_unicode_buffer('ChainingModeGCM')
        check(set_prop(algorithm,'ChainingMode',mode,C.sizeof(mode),0));check(make_key(algorithm,C.byref(handle),None,0,secret,32,0))
        info=Auth();info.size=C.sizeof(info);info.version=1
        info.nonce=C.addressof(n);info.nonce_size=len(nonce);info.aad=C.addressof(a);info.aad_size=len(aad);info.tag=C.addressof(t);info.tag_size=16
        count=u();check(crypt(handle,source,len(data),C.byref(info),None,0,out,len(data),C.byref(count),0))
        if count.value!=len(data):raise FileError('Unexpected encrypted recipe length.')
        return out.raw[:count.value],t.raw
    finally:
        if handle:destroy(handle)
        if algorithm:close(algorithm,0)
        C.memset(secret,0,C.sizeof(secret))
def compression(data,unpack=False):
    lib=dll('cabinet.dll');handle=C.c_void_p();size=C.c_size_t()
    create=bind(lib,'CreateDecompressor' if unpack else 'CreateCompressor',[C.c_uint32,C.c_void_p,C.POINTER(C.c_void_p)],C.c_int)
    call=bind(lib,'Decompress' if unpack else 'Compress',[C.c_void_p,C.c_void_p,C.c_size_t,C.c_void_p,C.c_size_t,C.POINTER(C.c_size_t)],C.c_int)
    close=bind(lib,'CloseDecompressor' if unpack else 'CloseCompressor',[C.c_void_p],C.c_int)
    if not create(4,None,C.byref(handle)):raise FileError('Windows compression is unavailable.')
    source=C.create_string_buffer(data)
    try:
        call(handle,source,len(data),None,0,C.byref(size))
        if not 0<size.value<=(MAX_PLAIN if unpack else MAX_FILE):raise FileError('Invalid or oversized recipe data.')
        output=C.create_string_buffer(size.value)
        if not call(handle,source,len(data),output,len(output),C.byref(size)):raise FileError('Damaged compressed recipe data.')
        return output.raw[:size.value]
    finally:close(handle)
def dpapi(data,unprotect=False):
    lib=dll('crypt32.dll');kernel=dll('kernel32.dll');raw=C.create_string_buffer(data);source=Blob(len(data),C.addressof(raw));out=Blob()
    if unprotect:
        call=bind(lib,'CryptUnprotectData',[C.POINTER(Blob),C.c_void_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.POINTER(Blob)],C.c_int)
        ok=call(C.byref(source),None,None,None,None,1,C.byref(out))
    else:
        call=bind(lib,'CryptProtectData',[C.POINTER(Blob),C.c_wchar_p,C.c_void_p,C.c_void_p,C.c_void_p,C.c_uint32,C.POINTER(Blob)],C.c_int)
        ok=call(C.byref(source),'Custom Town Merchant/Salvager recipe key',None,None,None,1,C.byref(out))
    if not ok:raise PasswordRequired('Open this recipe file in the program and unlock it on this Windows account.')
    try:return C.string_at(out.data,out.size)
    finally:bind(kernel,'LocalFree',[C.c_void_p],C.c_void_p)(out.data)
def key_path(path):return Path(str(path)+'.key')
def cached_key(raw,path):
    p=key_path(path)
    if not p.is_file():raise PasswordRequired('Enter this recipe file’s password.')
    cache=p.read_bytes()
    if len(cache)>65536 or not cache.startswith(KEY_MAGIC+hashlib.sha256(raw).digest()):raise PasswordRequired('Unlock this updated recipe file again.')
    key=dpapi(cache[40:],True)
    if len(key)!=32:raise FileError('Invalid local recipe key.')
    return key
def cache_bytes(raw,key):return KEY_MAGIC+hashlib.sha256(raw).digest()+dpapi(key)
def inspect(raw):
    if len(raw)<HEADER.size+16 or len(raw)>MAX_FILE:raise FileError('Invalid recipe file size.')
    magic,version,flags,reserved,rounds,salt,nonce,length=HEADER.unpack_from(raw)
    if magic!=MAGIC or version!=1 or reserved or flags not in (0,1):raise FileError('Unsupported recipe file format.')
    if rounds!=(ROUNDS if flags else 0) or not length or len(raw)!=HEADER.size+length+(16 if flags else 32):raise FileError('Damaged recipe file header.')
    if not flags and (salt!=bytes(16) or nonce!=bytes(12)):raise FileError('Invalid public recipe file header.')
    return bool(flags),salt,nonce,length
def model_for(scrap):return {'categories':['Recipes'],**{p:[] for p in core.STOCK_PROFILES},'scrap':deepcopy(scrap)}
def features_from(book):
    value=book.get('features',{'shop':True,'salvage':True,'market':'market-catalog' in book})
    if not isinstance(value,dict) or set(value)!={'shop','salvage','market'} or any(type(v) is not bool for v in value.values()):raise FileError('Choose Shop, Salvage and Market independently.')
    return dict(value)

def make_book(model,catalog,name,enabled=True,extras=None,features=None):
    extras=extras or {};selection=features if features is not None else features_from(extras)
    model=deepcopy(model)
    if not selection['shop']:
        for profile in core.STOCK_PROFILES:model[profile]=[]
    if not selection['salvage']:model['scrap']={'enabled':False,'rules':[]}
    core.validate(model,catalog)
    book={'recipe-book':{'version':1,'edition':core.EDITION,'name':name,'author':'MadMike','created_utc':datetime.now(timezone.utc).isoformat()},'features':dict(selection)}
    if selection['shop']:book.update({'town-vendor':{'enabled':enabled,'categories':list(model['categories'])},**{p:deepcopy(model[p]) for p in core.STOCK_PROFILES}})
    if selection['shop'] and model.get('alternate_gold_price',0):book['town-vendor']['alternate_gold_price']=model['alternate_gold_price']
    if selection['salvage']:book['scrap']=deepcopy(model['scrap'])
    if selection['shop'] or selection['salvage']:
        book['recipe-catalog']=[{'code':i.code,'name':i.name,'kind':i.kind,'types':sorted(i.types),'width':i.width,'height':i.height,'quest':i.quest} for i in catalog.values()]
    if selection['market']:
        import market_data
        book['market']=market_data.settings(extras.get('market',{}));book['market-catalog']=deepcopy(extras.get('market-catalog'))
    validate_book(book);return book
def validate_book(book):
    try:
        meta=book['recipe-book'];rows=book.get('recipe-catalog',[]);selection=features_from(book)
        allowed={'recipe-book','features','town-vendor','stock','alternate-stock','scrap','recipe-catalog','market','market-catalog'}
        if core.EDITION=='public' and (meta.get('edition','public')!='public' or set(book)-allowed):
            raise FileError('This file uses a different creator edition. Open it with the creator that made it.')
        if meta['version']!=1 or not isinstance(meta['name'],str) or len(meta['name'])>512 or not isinstance(rows,list) or len(rows)>4096:raise ValueError()
        if (selection['shop'] or selection['salvage']) and not rows:raise ValueError('Shop/Salvage needs its item catalog.')
        if selection['shop']!=('town-vendor' in book) or selection['salvage']!=('scrap' in book) or selection['market']!=('market-catalog' in book) or selection['market']!=('market' in book):raise ValueError('Included sections do not match the feature choices.')
        catalog={}
        for row in rows:
            if not core.valid_code(row['code']) or row['code'] in catalog or not isinstance(row['name'],str) or len(row['name'])>512:raise ValueError()
            if row['kind'] not in ('Weapon','Armor','Misc') or type(row['quest']) is not bool or not isinstance(row['types'],list) or len(row['types'])>64 or any(not isinstance(t,str) or len(t)>64 for t in row['types']):raise ValueError()
            core.integer(row['width'],1,32,'Width');core.integer(row['height'],1,32,'Height')
            catalog[row['code']]=core.CatalogItem(row['code'],row['name'],row['kind'],frozenset(row['types']),row['width'],row['height'],row['quest'])
        if type(book.get('town-vendor',{}).get('enabled',True)) is not bool:raise ValueError()
        if selection['market']:
            import market_data
            market_data.settings(book['market']);market_data.validate(book['market-catalog'])
        core.validate(core.model_from(book),catalog);return catalog
    except (KeyError,TypeError,ValueError,AttributeError) as error:raise FileError('Invalid recipe definitions or item catalog.') from error
def payload(book):
    validate_book(book);selection=features_from(book);model=core.model_from(book);lines=[k+' = []' for k in core.STOCK_PROFILES if selection['shop'] and k in book and not book[k]]+['[recipe-book]']
    lines += [k+' = '+core.value_text(v) for k,v in book['recipe-book'].items()]
    lines += ['','[features]']+[k+' = '+core.value_text(v) for k,v in selection.items()]
    if selection['shop']:lines += ['','[town-vendor]']+[k+' = '+core.value_text(v) for k,v in book['town-vendor'].items()]
    # Render the ordinary draft, retaining only sections selected for this file.
    rendered=core.render_owned(model,'\n')
    for path,block in core.sections(rendered):
        if path and (path[0]=='scrap' and selection['salvage'] or path[0] in core.STOCK_PROFILES and selection['shop']):lines.append(''.join(block))
    if selection['market']:lines += ['','[market]']+[k+' = '+core.value_text(v) for k,v in book['market'].items()]
    for row in book.get('recipe-catalog',[]):
        lines += ['','[[recipe-catalog]]']+[k+' = '+core.value_text(v) for k,v in row.items()]
    raw=('\n'.join(lines)+'\n').encode('utf-8')
    if len(raw)>MAX_PLAIN:raise FileError('Recipe book is too large.')
    return raw
def encode(book,password='',reuse=None):
    shop=compression(payload(book));market=b''
    if features_from(book)['market']:
        import market_data
        market=compression(market_data.dumps(book['market-catalog']))
    data=PARTS.pack(PART_MAGIC,len(shop),len(market))+shop+market
    if password or reuse:
        if password:
            if not 12<=len(password)<=1024:raise FileError('Use a password of 12–1024 characters, or choose no password.')
            salt=secrets.token_bytes(16);key=hashlib.pbkdf2_hmac('sha256',password.encode('utf-8'),salt,ROUNDS,32)
        else:key,salt=reuse
        nonce=secrets.token_bytes(12);header=HEADER.pack(MAGIC,1,1,0,ROUNDS,salt,nonce,len(data));data,tag=aes(data,key,nonce,header)
        return header+data+tag,key
    header=HEADER.pack(MAGIC,1,0,0,0,bytes(16),bytes(12),len(data));return header+data+hashlib.sha256(header+data).digest(),None
def decode(raw,password=None,path=None):
    protected,salt,nonce,length=inspect(raw);data=raw[HEADER.size:HEADER.size+length];key=None
    if protected:
        if password is None:
            if path is None:raise PasswordRequired('Enter this recipe file’s password.')
            key=cached_key(raw,path)
        else:
            if len(password)>1024:raise FileError('Password is too long.')
            key=hashlib.pbkdf2_hmac('sha256',password.encode('utf-8'),salt,ROUNDS,32)
        data,_=aes(data,key,nonce,raw[:HEADER.size],raw[-16:])
    elif not hmac.compare_digest(hashlib.sha256(raw[:-32]).digest(),raw[-32:]):raise FileError('Damaged recipe file.')
    try:
        if len(data)<PARTS.size:raise ValueError('Missing sections.')
        magic,shop_size,market_size=PARTS.unpack_from(data)
        if magic!=PART_MAGIC or not shop_size or len(data)!=PARTS.size+shop_size+market_size:raise ValueError('Damaged section lengths.')
        book=tomllib.loads(compression(data[PARTS.size:PARTS.size+shop_size],True).decode('utf-8'))
        if market_size:book['market-catalog']=tomllib.loads(compression(data[PARTS.size+shop_size:],True).decode('utf-8'))
    except (ValueError,UnicodeError) as error:raise FileError('Damaged recipe contents.') from error
    validate_book(book);return book,key,salt
def read(path,password=None):
    path=Path(path)
    if path.stat().st_size>MAX_FILE:raise FileError('Recipe file is too large.')
    return decode(path.read_bytes(),password,path)
def active_mod(path):
    path=Path(path).resolve()
    location=path.name=='shop-and-salvage'+EXT and path.parent.name=='custom-town-merchant-salvager'
    return path.parents[3] if location and path.parents[1].name=='config' and path.parents[2].name=='d2rloader' else None
def file_plan(path,raw,key):
    path=Path(path).resolve();plan={path:raw}
    if key is not None:plan[key_path(path)]=cache_bytes(raw,key)
    elif key_path(path).exists():plan[key_path(path)]=b''
    return plan
def save(path,book,password='',reuse=None,expected=None):
    raw,key=encode(book,password,reuse);path=Path(path).resolve();mod=active_mod(path)
    plan=file_plan(path,raw,key) if mod else {path:raw}
    if mod:
        strings=mod/(mod.name+'.mpq')/'data/local/lng/strings/ui.json'
        old=strings.read_bytes();name=book['recipe-book']['name']
        if core.string_record(old,core.NAME_KEY)[3]['enUS']!=name:plan[strings]=core.rename_merchant(old,name)
    originals={p:p.read_bytes() if p.is_file() else None for p in plan}
    if expected is not None:
        if originals[path]!=expected:raise FileError('This file changed since opening. Reopen it before saving.')
        originals[path]=expected
    if mod:core.commit(mod,plan,originals)
    else:
        import os,tempfile
        path.parent.mkdir(parents=True,exist_ok=True)
        with tempfile.NamedTemporaryFile(dir=path.parent,delete=False) as f:
            temporary=Path(f.name);f.write(raw);f.flush();os.fsync(f.fileno())
        try:os.replace(temporary,path)
        finally:temporary.unlink(missing_ok=True)
    return key,inspect(raw)[1]
def outcomes(book):
    catalog=validate_book(book);rules=core.unified_salvage(book.get('scrap',{})).get('rules',[]);result=[]
    for r in rules:
        entry={'rule':r,'inputs':[]}
        if r.get('rewards'):
            entry['lottery']=deepcopy(r['rewards']);entry['lottery']['failure_chance_percent']=r.get('failure_chance_percent',0);entry['lottery']['enabled']=r.get('enabled',True)
        result.append(entry)
    for item in catalog.values():
        if item.quest:continue
        for q in core.QUALITIES:
            for entry in result:
                r=entry['rule']
                if not r.get('enabled',True) or r.get('uniques') or r.get('sets'):continue
                if r.get('qualities') and q not in r['qualities']:continue
                if not r.get('codes') and not r.get('types') or item.code in r.get('codes',[]) or item.types.intersection(r.get('types',[])):
                    entry['inputs'].append((item.code,item.name,q));break
    for entry in result:
        r=entry['rule']
        for quality,key in ((7,'uniques'),(5,'sets')):
            if r.get('enabled',True):entry['inputs'].extend(('',name,quality) for name in r.get(key,[]))
    if features_from(book)['market']:result.append({'rule':{'id':'Market'},'inputs':[],'market':book['market-catalog']})
    return result
