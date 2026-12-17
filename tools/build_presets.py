"""Build the public example from its editable Salvage and Market inputs. MIT, MadMike."""
from pathlib import Path
import argparse,tomllib
import editor_core as core,recipe_file as files,market_data

def build(salvage,market,output):
    book=tomllib.loads(Path(salvage).read_text(encoding='utf-8'))
    book['features']={'shop':False,'salvage':True,'market':True}
    book.pop('town-vendor',None);book.pop('stock',None)
    book['market']=market_data.DEFAULTS.copy()
    book['market-catalog']=market_data.validate(tomllib.loads(Path(market).read_text(encoding='utf-8')))
    files.validate_book(book);raw,key=files.encode(book)
    assert key is None and files.decode(raw)[0]==book
    output=Path(output);output.parent.mkdir(parents=True,exist_ok=True);output.write_bytes(raw)
    return book
if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    for key in ('salvage','market','output'):p.add_argument('--'+key,type=Path,required=True)
    a=p.parse_args();b=build(a.salvage,a.market,a.output)
    print(f"Wrote {len(b['market-catalog']['entries'])} Market templates; Shop omitted.")
