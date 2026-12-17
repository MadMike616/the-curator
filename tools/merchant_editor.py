"""The Curator merchant and Salvage rule editor. Python 3.11+, Tk. MIT, MadMike."""
from __future__ import annotations
from copy import deepcopy
from pathlib import Path
import argparse
import ctypes
import tkinter as tk
from tkinter import ttk,messagebox,simpledialog,filedialog
import editor_core as core


def tree(parent,columns,widths,height=12):
    frame=ttk.Frame(parent);frame.columnconfigure(0,weight=1);frame.rowconfigure(0,weight=1)
    view=ttk.Treeview(frame,columns=columns,show='headings',selectmode='extended',height=height)
    for column,width in zip(columns,widths):view.heading(column,text=column);view.column(column,width=width,minwidth=45,stretch=column=='Item')
    scroll=ttk.Scrollbar(frame,orient='vertical',command=view.yview);view.configure(yscrollcommand=scroll.set)
    view.grid(row=0,column=0,sticky='nsew');scroll.grid(row=0,column=1,sticky='ns')
    return frame,view


def quality_value(text,options):
    for number,name in options.items():
        if text==f'{number} — {name}':return number
    raise ValueError('Choose an item quality.')


def quality_options(options):return [f'{n} — {name}' for n,name in options.items()]


class Picker(tk.Toplevel):
    def __init__(self,parent,catalog,multiple=False):
        super().__init__(parent);self.title('Choose items');self.geometry('820x570');self.minsize(620,380)
        self.transient(parent);self.result=[];self.catalog=catalog;self.multiple=multiple
        self.columnconfigure(0,weight=1);self.rowconfigure(1,weight=1)
        top=ttk.Frame(self,padding=12);top.grid(row=0,column=0,sticky='ew');top.columnconfigure(1,weight=1)
        ttk.Label(top,text='Search name, code or type').grid(row=0,column=0,padx=(0,12))
        self.search=tk.StringVar();entry=ttk.Entry(top,textvariable=self.search);entry.grid(row=0,column=1,sticky='ew')
        frame,self.items=tree(self,('Item','Code','Kind','Size'),(420,80,100,60));frame.grid(row=1,column=0,sticky='nsew',padx=12)
        self.items.configure(selectmode='extended' if multiple else 'browse')
        self.items.bind('<Double-1>',lambda _:self.accept())
        footer=ttk.Frame(self,padding=12);footer.grid(row=2,column=0,sticky='ew')
        ttk.Label(footer,text='Ctrl/Shift selects multiple items.' if multiple else 'Choose one base item.').pack(side='left')
        ttk.Button(footer,text='Choose',command=self.accept).pack(side='right');ttk.Button(footer,text='Cancel',command=self.destroy).pack(side='right',padx=8)
        self.search.trace_add('write',lambda *_:self.populate());self.populate();entry.focus_set();self.grab_set()

    def populate(self):
        needle=self.search.get().strip().casefold();self.items.delete(*self.items.get_children())
        for item in self.catalog.values():
            if needle and needle not in (item.name+' '+item.code+' '+' '.join(item.types)).casefold():continue
            self.items.insert('','end',iid=item.code,values=(item.name,item.code,item.kind,f'{item.width}×{item.height}'))

    def accept(self):
        self.result=list(self.items.selection())
        if self.result:self.destroy()


class ItemDialog(tk.Toplevel):
    def __init__(self,parent,catalog,entry,categories=None):
        super().__init__(parent);self.title('Stock item' if categories else 'Salvage output');self.resizable(False,False)
        self.transient(parent);self.catalog=catalog;self.entry=deepcopy(entry);self.categories=categories;self.result=None;self.vars={}
        body=ttk.Frame(self,padding=18);body.grid();body.columnconfigure(1,weight=1)
        self.field(body,0,'Item code','code',entry.get('code','r01'))
        ttk.Button(body,text='Browse…',command=self.choose).grid(row=0,column=2,padx=(10,0))
        options=core.STOCK_QUALITIES if categories else core.QUALITIES
        self.options=options
        self.field(body,1,'Quality','quality',f"{entry.get('quality',2)} — {options[entry.get('quality',2)]}",quality_options(options))
        if categories:
            self.field(body,2,'Category','category',entry.get('category',categories[0]),categories)
            self.field(body,3,'Copies','quantity',entry.get('quantity',1))
            note='Copies are separate items placed in the merchant tab.'
        else:
            self.field(body,2,'Minimum copies','quantity_min',entry.get('quantity_min',1))
            self.field(body,3,'Maximum copies','quantity_max',entry.get('quantity_max',entry.get('quantity_min',1)))
            self.field(body,4,'Chance % (independent)','chance_percent',entry.get('chance_percent',100))
            self.field(body,5,'Weight (weighted)','weight',entry.get('weight',1))
            self.field(body,6,'Item level','item_level',entry.get('item_level',1))
            note='Chance is used in Independent mode; weight in Weighted mode.\nCopies are separate rewards for each input item.'
        ttk.Label(body,text=note,foreground='#555555').grid(row=8,column=0,columnspan=3,sticky='w',pady=(14,12))
        buttons=ttk.Frame(body);buttons.grid(row=9,column=0,columnspan=3,sticky='e')
        ttk.Button(buttons,text='Cancel',command=self.destroy).pack(side='right',padx=(8,0));ttk.Button(buttons,text='Apply',command=self.accept).pack(side='right')
        self.grab_set()

    def field(self,body,row,label,key,value,options=None):
        ttk.Label(body,text=label).grid(row=row,column=0,sticky='w',padx=(0,18),pady=6)
        var=tk.StringVar(value=str(value));self.vars[key]=var
        widget=ttk.Combobox(body,textvariable=var,values=options,state='readonly',width=28) if options else ttk.Entry(body,textvariable=var,width=31)
        widget.grid(row=row,column=1,sticky='ew')

    def choose(self):
        picker=Picker(self,self.catalog);self.wait_window(picker)
        if picker.result:self.vars['code'].set(picker.result[0])

    def accept(self):
        try:
            row={'code':self.vars['code'].get().strip(),'quality':quality_value(self.vars['quality'].get(),self.options)}
            if row['code'] not in self.catalog:raise ValueError('Choose an existing item code.')
            if self.categories:
                row|={'category':self.vars['category'].get(),'quantity':int(self.vars['quantity'].get())}
                core.integer(row['quantity'],1,100,'Copies')
            else:
                for key in ('quantity_min','quantity_max','weight','item_level'):row[key]=int(self.vars[key].get())
                row['chance_percent']=float(self.vars['chance_percent'].get())
                core.integer(row['quantity_min'],1,64,'Minimum copies');core.integer(row['quantity_max'],row['quantity_min'],64,'Maximum copies')
                core.integer(row['weight'],1,1000000,'Weight');core.integer(row['item_level'],1,99,'Item level');core.percentage(row['chance_percent'],'Output chance')
            self.result=row;self.destroy()
        except ValueError as error:messagebox.showerror('Check item settings',str(error),parent=self)


class Editor(ttk.Frame):
    def __init__(self,root,session):
        super().__init__(root,padding=16);self.root=root;self.session=session;self.model=deepcopy(session.model)
        self.selected_rule=None;self.draft_outputs=[];self.draft_original=None;self.loading_rule=False;self.search_after=None
        self.grid(sticky='nsew');root.columnconfigure(0,weight=1);root.rowconfigure(0,weight=1)
        self.columnconfigure(0,weight=1);self.rowconfigure(1,weight=1)
        heading=ttk.Frame(self);heading.grid(row=0,column=0,sticky='ew',pady=(0,14));heading.columnconfigure(1,weight=1)
        ttk.Label(heading,text='Custom Town Merchant/Salvager',font=('Segoe UI',15,'bold')).grid(row=0,column=0,sticky='w',padx=(0,25))
        ttk.Label(heading,text='Merchant & Salvage editor',font=('Segoe UI',12)).grid(row=0,column=1,sticky='w')
        ttk.Label(heading,text=session.mod.name,foreground='#555555').grid(row=0,column=2,sticky='e')
        import recipe_file as files,market_data
        current=getattr(session,'recipe_book',None) or getattr(session,'document',{})
        self.features={key:tk.BooleanVar(value=value) for key,value in files.features_from(current).items()}
        self.market_catalog=deepcopy(current.get('market-catalog'))
        initial_market=market_data.settings(current.get('market',{}))
        self.market_runtime_enabled=initial_market['enabled']
        self.market_vars={key:tk.StringVar(value=str(value)) for key,value in initial_market.items() if key!='enabled'}
        choices=ttk.Frame(heading);choices.grid(row=1,column=0,columnspan=3,sticky='w',pady=(10,0))
        ttk.Label(choices,text='Include in .curator file:').pack(side='left',padx=(0,12))
        for key,label in [('shop','Shop'),('salvage','Salvage'),('market','Market')]:ttk.Checkbutton(choices,text=label,variable=self.features[key],command=self.feature_changed).pack(side='left',padx=8)
        self.notebook=ttk.Notebook(self);self.notebook.grid(row=1,column=0,sticky='nsew')
        self.stock_tab=ttk.Frame(self.notebook,padding=12);self.scrap_tab=ttk.Frame(self.notebook,padding=12)
        self.notebook.add(self.stock_tab,text='  Merchant stock  ');self.notebook.add(self.scrap_tab,text='  Salvage rules  ')
        self.build_stock();self.build_scrap();self.build_market()
        footer=ttk.Frame(self);footer.grid(row=2,column=0,sticky='ew',pady=(14,0));footer.columnconfigure(0,weight=1)
        self.status=tk.StringVar(value='Changes take effect after restarting D2RLoader. Saves include backups and the IHT copy.')
        ttk.Label(footer,textvariable=self.status,wraplength=900).grid(row=0,column=0,sticky='w')
        ttk.Button(footer,text='Save changes',command=self.save).grid(row=0,column=1,padx=(16,0),ipadx=12,ipady=4)
        root.protocol('WM_DELETE_WINDOW',self.close)
        self.refresh_stock();self.populate_catalog();self.refresh_rules(0 if self.rules else None)

    @property
    def rules(self):return self.model['scrap'].setdefault('rules',[])

    def feature_values(self):return {key:var.get() for key,var in self.features.items()}

    def feature_changed(self):
        if self.features['market'].get() and self.market_catalog is None:
            import editor_core as core,recipe_file as files
            default=core.default_recipe_path().with_name('market.curator')
            if default.is_file():
                book=files.read(default)[0];self.market_catalog=deepcopy(book['market-catalog']);self.market_runtime_enabled=book['market']['enabled']
                for key,var in self.market_vars.items():var.set(str(book['market'][key]))
        self.market_summary.set(f"{len(self.market_catalog['entries']):,} item templates; {len(self.market_catalog['currencies'])} currencies." if self.market_catalog else 'Import Market definitions or load a Market preset before including Market.')

    def market_values(self):
        import market_data
        if not self.features['market'].get():return {}
        values={'enabled':self.market_runtime_enabled,**{key:int(var.get()) for key,var in self.market_vars.items()}}
        return {'market':market_data.settings(values),'market-catalog':deepcopy(self.market_catalog)}

    def build_market(self):
        tab=ttk.Frame(self.notebook,padding=16);self.notebook.add(tab,text='  Market  ')
        self.market_summary=tk.StringVar();ttk.Label(tab,textvariable=self.market_summary,font=('Segoe UI',12)).grid(row=0,column=0,columnspan=2,sticky='w',pady=(0,18))
        labels={'listings':'Simulated offers','refresh_seconds':'Refresh cadence (seconds)','minimum_lifetime_seconds':'Minimum offer lifetime (seconds)','maximum_lifetime_seconds':'Maximum offer lifetime (seconds)','sale_lifetime_seconds':'Player listing lifetime (seconds)'}
        for row,(key,var) in enumerate(self.market_vars.items(),1):
            ttk.Label(tab,text=labels[key]).grid(row=row,column=0,sticky='w',padx=(0,20),pady=6);ttk.Entry(tab,textvariable=var,width=16).grid(row=row,column=1,sticky='w')
        bar=ttk.Frame(tab);bar.grid(row=7,column=0,columnspan=2,sticky='w',pady=18)
        ttk.Button(bar,text='Import Market definitions…',command=self.import_market).pack(side='left')
        ttk.Button(bar,text='Export editable Market source…',command=self.export_market).pack(side='left',padx=12)
        ttk.Label(tab,text='The .curator file stores this catalog in a separate compressed section.\nThe game reads it on first Market use. Exports are for editing, not active configuration.').grid(row=8,column=0,columnspan=2,sticky='w')
        self.feature_changed()

    def import_market(self):
        import tomllib,market_data
        path=filedialog.askopenfilename(parent=self.root,title='Import Market source',filetypes=[('Market source','*.toml')])
        if not path:return
        try:
            catalog,settings=market_data.from_toml(tomllib.loads(Path(path).read_text(encoding='utf-8-sig')))
            self.market_catalog=catalog
            self.market_runtime_enabled=settings['enabled']
            for key,var in self.market_vars.items():var.set(str(settings[key]))
            self.features['market'].set(True);self.feature_changed();self.status.set('Market changes staged. Save changes to install them.')
        except (ValueError,OSError) as error:self.error(error)

    def export_market(self):
        import market_data
        try:
            if self.market_catalog is None:raise ValueError('Load Market definitions first.')
            path=filedialog.asksaveasfilename(parent=self.root,title='Export editable Market source',defaultextension='.toml',initialfile='market-source.toml',filetypes=[('Market source','*.toml')])
            if not path:return
            document=deepcopy(self.market_catalog);document['market']=market_data.settings({'enabled':self.market_runtime_enabled,**{key:int(var.get()) for key,var in self.market_vars.items()}})
            Path(path).write_bytes(market_data.dumps(document));self.status.set('Market source exported. Import the edited source, then save the .curator file.')
        except (ValueError,OSError) as error:self.error(error)

    def build_stock(self):
        tab=self.stock_tab;tab.columnconfigure(0,weight=1);tab.rowconfigure(2,weight=1)
        options=ttk.Frame(tab);options.grid(row=0,column=0,sticky='ew',pady=(0,12))
        ttk.Label(options,text='Merchant name').pack(side='left');self.name=tk.StringVar(value=self.session.name)
        ttk.Entry(options,textvariable=self.name,width=31).pack(side='left',padx=(10,20))
        ttk.Label(options,text='A renamed merchant uses your custom name in all languages.',foreground='#555555').pack(side='left')
        if hasattr(self.session,'package'):
            ttk.Button(options,text='Appearance…',command=self.change_appearance).pack(side='right')
        bar=ttk.Frame(tab);bar.grid(row=1,column=0,sticky='ew',pady=(0,10))
        self.profile=tk.StringVar(value=core.PROFILE_NAMES[core.STOCK_PROFILES[0]])
        self.profile_box=None
        if len(core.STOCK_PROFILES)>1:
            ttk.Label(bar,text='Stock profile').pack(side='left')
            self.profile_box=ttk.Combobox(bar,textvariable=self.profile,values=[core.PROFILE_NAMES[p] for p in core.STOCK_PROFILES],state='readonly',width=18)
            self.profile_box.pack(side='left',padx=(10,20));self.profile_box.bind('<<ComboboxSelected>>',lambda _:self.refresh_stock())
        ttk.Label(bar,text='Category').pack(side='left');self.category=tk.StringVar(value=self.model['categories'][0])
        self.category_box=ttk.Combobox(bar,textvariable=self.category,values=self.model['categories'],state='readonly',width=15);self.category_box.pack(side='left',padx=(10,8))
        for label,action in [('Add',self.add_category),('Rename',self.rename_category),('Remove',self.remove_category)]:ttk.Button(bar,text=label,command=action,width=8).pack(side='left',padx=3)
        panes=ttk.Panedwindow(tab,orient='horizontal');panes.grid(row=2,column=0,sticky='nsew')
        catalog=ttk.Labelframe(panes,text='Available items',padding=10);stock=ttk.Labelframe(panes,text='Items for sale',padding=10)
        panes.add(catalog,weight=1);panes.add(stock,weight=1)
        for panel in (catalog,stock):panel.columnconfigure(0,weight=1);panel.rowconfigure(1,weight=1)
        searchbar=ttk.Frame(catalog);searchbar.grid(row=0,column=0,sticky='ew',pady=(0,10));searchbar.columnconfigure(1,weight=1)
        ttk.Label(searchbar,text='Search').grid(row=0,column=0,padx=(0,8));self.search=tk.StringVar();ttk.Entry(searchbar,textvariable=self.search).grid(row=0,column=1,sticky='ew')
        self.search.trace_add('write',self.schedule_search)
        frame,self.catalog_view=tree(catalog,('Item','Code','Kind','Size'),(240,65,75,55),18);frame.grid(row=1,column=0,sticky='nsew')
        self.catalog_view.bind('<Double-1>',lambda _:self.add_stock())
        actions=ttk.Frame(catalog);actions.grid(row=2,column=0,sticky='ew',pady=(10,0))
        ttk.Label(actions,text='Quality').pack(side='left');self.add_quality=tk.StringVar(value='2 — Normal')
        ttk.Combobox(actions,textvariable=self.add_quality,values=quality_options(core.STOCK_QUALITIES),state='readonly',width=13).pack(side='left',padx=6)
        ttk.Label(actions,text='Copies').pack(side='left');self.add_copies=tk.StringVar(value='1')
        ttk.Spinbox(actions,from_=1,to=100,textvariable=self.add_copies,width=4).pack(side='left',padx=6)
        ttk.Button(actions,text='Add selected →',command=self.add_stock).pack(side='right')
        ttk.Label(stock,text='Select items to edit or remove. Ctrl/Shift selects several.',foreground='#555555').grid(row=0,column=0,sticky='w',pady=(0,10))
        frame,self.stock_view=tree(stock,('Item','Code','Quality','Copies','Category'),(235,65,70,55,80),18);frame.grid(row=1,column=0,sticky='nsew')
        self.stock_view.bind('<Double-1>',lambda _:self.edit_stock())
        actions=ttk.Frame(stock);actions.grid(row=2,column=0,sticky='ew',pady=(10,0))
        self.stock_summary=tk.StringVar();ttk.Label(actions,textvariable=self.stock_summary).pack(side='left')
        ttk.Button(actions,text='Remove',command=self.remove_stock).pack(side='right');ttk.Button(actions,text='Edit',command=self.edit_stock).pack(side='right',padx=8)
        ttk.Label(tab,text='Each category has 100 cells. Item dimensions and native packing limit what fits.',foreground='#555555').grid(row=3,column=0,sticky='w',pady=(10,0))

    def change_appearance(self):
        import appearance
        dialog=tk.Toplevel(self.root);dialog.title('Curator appearance');dialog.resizable(False,False);dialog.transient(self.root)
        panel=ttk.Frame(dialog,padding=18);panel.pack(fill='both',expand=True)
        ttk.Label(panel,text='Choose an extracted D2R UnitDefinition and its matching compiled animation bundles.\nTheir meshes, textures, skeleton and other referenced assets must exist in the game/mod.\nUse a compatible neutral/walk model. This changes HD appearance; legacy sprites stay unchanged.',wraplength=650).grid(row=0,column=0,columnspan=3,sticky='w',pady=(0,14))
        fields=[]
        for row,label in enumerate(('UnitDefinition JSON','combined.animations','combined.timelines'),1):
            value=tk.StringVar();fields.append(value)
            ttk.Label(panel,text=label).grid(row=row,column=0,sticky='w',padx=(0,10),pady=4)
            ttk.Entry(panel,textvariable=value,width=60).grid(row=row,column=1)
            def choose(v=value,title=label):
                path=filedialog.askopenfilename(parent=dialog,title='Choose '+title)
                if path:v.set(path)
            ttk.Button(panel,text='Browse…',command=choose).grid(row=row,column=2,padx=(8,0))
        def accept(default=False):
            try:
                paths=appearance.defaults() if default else [Path(v.get()) for v in fields]
                name=appearance.stage(self.session,*paths)
                self.status.set('Appearance staged: '+name+'. Save changes to install it, then restart D2RLoader.')
                dialog.destroy()
            except (ValueError,OSError) as error:messagebox.showerror('Could not stage appearance',str(error),parent=dialog)
        buttons=ttk.Frame(panel);buttons.grid(row=4,column=0,columnspan=3,sticky='e',pady=(16,0))
        ttk.Button(buttons,text='Restore Dark Wanderer',command=lambda:accept(True)).pack(side='left',padx=5)
        ttk.Button(buttons,text='Stage selected model',command=accept).pack(side='left',padx=5)
        ttk.Button(buttons,text='Cancel',command=dialog.destroy).pack(side='left',padx=5)
        dialog.grab_set();self.wait_window(dialog)

    def profile_key(self):return next(p for p in core.STOCK_PROFILES if core.PROFILE_NAMES[p]==self.profile.get())

    def schedule_search(self,*_):
        if self.search_after:self.after_cancel(self.search_after)
        self.search_after=self.after(180,self.populate_catalog)

    def populate_catalog(self):
        self.search_after=None;needle=self.search.get().strip().casefold();self.catalog_view.delete(*self.catalog_view.get_children())
        for item in self.session.catalog.values():
            if needle and needle not in (item.name+' '+item.code+' '+' '.join(item.types)).casefold():continue
            self.catalog_view.insert('','end',iid=item.code,values=(item.name,item.code,item.kind,f'{item.width}×{item.height}'))

    def refresh_stock(self):
        self.category_box.configure(values=self.model['categories'])
        if self.category.get() not in self.model['categories']:self.category.set(self.model['categories'][0])
        self.stock_view.delete(*self.stock_view.get_children());entries=self.model[self.profile_key()]
        for i,row in enumerate(entries):
            item=self.session.catalog.get(row['code']);self.stock_view.insert('','end',iid=str(i),values=(item.name if item else '?',row['code'],core.QUALITIES[row.get('quality',2)],row.get('quantity',1),row['category']))
        self.stock_summary.set(f"{len(entries)} entries · {sum(r.get('quantity',1) for r in entries)} copies")

    def update_model(self,candidate):
        core.validate(candidate,self.session.catalog);self.model=candidate;self.refresh_stock()

    def add_stock(self):
        try:
            codes=self.catalog_view.selection()
            if not codes:return
            qty=int(self.add_copies.get());quality=quality_value(self.add_quality.get(),core.STOCK_QUALITIES);candidate=deepcopy(self.model)
            entries=candidate[self.profile_key()]
            for code in codes:
                found=next((r for r in entries if r['code']==code and r['category']==self.category.get() and r.get('quality',2)==quality),None)
                if found:found['quantity']=found.get('quantity',1)+qty
                else:entries.append({'code':code,'category':self.category.get(),'quantity':qty,'quality':quality})
            self.update_model(candidate)
        except ValueError as error:self.error(error)

    def edit_stock(self):
        selected=self.stock_view.selection()
        if len(selected)!=1:return
        i=int(selected[0]);dialog=ItemDialog(self.root,self.session.catalog,self.model[self.profile_key()][i],self.model['categories']);self.wait_window(dialog)
        if dialog.result:
            candidate=deepcopy(self.model);candidate[self.profile_key()][i]=dialog.result
            try:self.update_model(candidate)
            except ValueError as error:self.error(error)

    def remove_stock(self):
        selected=set(map(int,self.stock_view.selection()));self.model[self.profile_key()]=[r for i,r in enumerate(self.model[self.profile_key()]) if i not in selected];self.refresh_stock()

    def add_category(self):
        if len(self.model['categories'])>=4:self.error('The native merchant supports at most four category tabs.');return
        value=simpledialog.askstring('Add category','Category name:',parent=self.root)
        if value is not None:
            candidate=deepcopy(self.model);candidate['categories'].append(value)
            try:self.update_model(candidate);self.category.set(value)
            except ValueError as error:self.error(error)

    def rename_category(self):
        old=self.category.get();value=simpledialog.askstring('Rename category','Category name:',initialvalue=old,parent=self.root)
        if value is not None:
            candidate=deepcopy(self.model);candidate['categories'][candidate['categories'].index(old)]=value
            for profile in core.STOCK_PROFILES:
                for row in candidate[profile]:
                    if row['category']==old:row['category']=value
            try:self.update_model(candidate);self.category.set(value)
            except ValueError as error:self.error(error)

    def remove_category(self):
        old=self.category.get();candidate=deepcopy(self.model);candidate['categories'].remove(old)
        try:self.update_model(candidate)
        except ValueError as error:self.error(str(error)+' Remove or reassign this category’s items from the stock lists first.')

    def build_scrap(self):
        tab=self.scrap_tab;tab.columnconfigure(0,weight=1);tab.rowconfigure(1,weight=1)
        head=ttk.Frame(tab);head.grid(row=0,column=0,sticky='ew',pady=(0,12));self.scrap_enabled=tk.BooleanVar(value=self.model['scrap'].get('enabled',False))
        ttk.Checkbutton(head,text='Enable Salvage',variable=self.scrap_enabled).pack(side='left',padx=(0,24))
        ttk.Label(head,text='Rules run from top to bottom. The first matching rule is used for each item.',foreground='#555555').pack(side='left')
        panes=ttk.Panedwindow(tab,orient='horizontal');panes.grid(row=1,column=0,sticky='nsew')
        left=ttk.Frame(panes,padding=(0,0,12,0));right=ttk.Frame(panes,padding=(12,0,0,0));panes.add(left,weight=1);panes.add(right,weight=4)
        left.columnconfigure(0,weight=1);left.rowconfigure(0,weight=1)
        frame,self.rule_view=tree(left,('Rule',),(220,),18);self.rule_view.configure(selectmode='browse');frame.grid(row=0,column=0,sticky='nsew')
        self.rule_view.bind('<<TreeviewSelect>>',self.select_rule)
        controls=ttk.Frame(left);controls.grid(row=1,column=0,sticky='ew',pady=(10,0))
        for text,action in [('Add',self.add_rule),('Remove',self.remove_rule),('↑',lambda:self.move_rule(-1)),('↓',lambda:self.move_rule(1))]:ttk.Button(controls,text=text,command=action,width=7 if len(text)>1 else 3).pack(side='left',padx=2)
        right.columnconfigure(0,weight=1);right.rowconfigure(1,weight=1)
        match=ttk.Labelframe(right,text='Match input items',padding=12);match.grid(row=0,column=0,sticky='ew',pady=(0,12));match.columnconfigure(1,weight=1)
        self.rule_vars={k:tk.StringVar() for k in ('id','codes','types','failure_chance_percent','output_mode','rolls')}
        for row,(label,key) in enumerate([('Rule ID / name','id'),('Exact codes (comma-separated)','codes'),('Types / parent types (comma-separated)','types')]):
            ttk.Label(match,text=label).grid(row=row,column=0,sticky='w',pady=4,padx=(0,14));ttk.Entry(match,textvariable=self.rule_vars[key]).grid(row=row,column=1,sticky='ew',pady=4)
        ttk.Button(match,text='Choose…',command=self.choose_inputs).grid(row=1,column=2,padx=(8,0))
        ttk.Label(match,text='Codes and types are alternatives. Empty codes/types match every non-quest item.',foreground='#555555').grid(row=3,column=0,columnspan=3,sticky='w',pady=(4,9))
        ttk.Label(match,text='Qualities (none = any)').grid(row=4,column=0,sticky='nw',pady=4)
        qualities=ttk.Frame(match);qualities.grid(row=4,column=1,columnspan=2,sticky='ew');self.quality_vars={}
        for i,(number,name) in enumerate(core.QUALITIES.items()):
            var=tk.BooleanVar();self.quality_vars[number]=var;ttk.Checkbutton(qualities,text=name,variable=var).grid(row=i//4,column=i%4,sticky='w',padx=(0,12))
        chances=ttk.Frame(match);chances.grid(row=5,column=0,columnspan=3,sticky='ew',pady=(10,0))
        ttk.Label(chances,text='Failure %').pack(side='left');ttk.Spinbox(chances,from_=0,to=100,increment=.01,textvariable=self.rule_vars['failure_chance_percent'],width=7).pack(side='left',padx=(8,18))
        ttk.Label(chances,text='Output mode').pack(side='left');ttk.Combobox(chances,textvariable=self.rule_vars['output_mode'],values=['independent','weighted'],state='readonly',width=13).pack(side='left',padx=(8,18))
        ttk.Label(chances,text='Weighted rolls').pack(side='left');ttk.Spinbox(chances,from_=1,to=16,textvariable=self.rule_vars['rolls'],width=4).pack(side='left',padx=8)
        outputs=ttk.Labelframe(right,text='Possible rewards',padding=12);outputs.grid(row=1,column=0,sticky='nsew');outputs.columnconfigure(0,weight=1);outputs.rowconfigure(1,weight=1)
        ttk.Label(outputs,text='Independent: roll every reward chance. Weighted: draw rewards by relative weight.',foreground='#555555').grid(row=0,column=0,sticky='w',pady=(0,8))
        frame,self.output_view=tree(outputs,('Item','Code','Quality','Copies','Chance %','Weight','Level'),(215,60,70,60,70,60,55),8);frame.grid(row=1,column=0,sticky='nsew')
        self.output_view.bind('<Double-1>',lambda _:self.edit_output())
        buttons=ttk.Frame(outputs);buttons.grid(row=2,column=0,sticky='ew',pady=(10,0))
        ttk.Button(buttons,text='Add reward',command=self.add_output).pack(side='left');ttk.Button(buttons,text='Edit',command=self.edit_output).pack(side='left',padx=8);ttk.Button(buttons,text='Remove',command=self.remove_output).pack(side='left')
        ttk.Button(buttons,text='Apply rule',command=self.apply_rule).pack(side='right')
        ttk.Label(tab,text='Each item rolls separately. Failure destroys its input and sockets. Rewards stay on Salvage for collection.',foreground='#555555').grid(row=2,column=0,sticky='w',pady=(10,0))
        files=ttk.Frame(tab);files.grid(row=3,column=0,sticky='ew',pady=(8,0))
        ttk.Button(files,text='Export merchant / recipe file…',command=self.export_file).pack(side='left')
        ttk.Button(files,text='Open / edit file…',command=self.open_file).pack(side='left',padx=10)
        ttk.Button(files,text='Lottery rewards…',command=self.edit_lottery).pack(side='left')
        ttk.Button(files,text='Load preset…',command=self.load_preset).pack(side='left',padx=10)

    def edit_lottery(self):
        import lottery_editor
        value=self.model['scrap'].get('lottery')
        if not value:
            messagebox.showinfo('No lottery loaded','Load a supplied preset first, or continue using the ordered Salvage rules.',parent=self.root);return
        dialog=lottery_editor.Editor(self.root,value,self.session.catalog);self.wait_window(dialog)
        if dialog.result is not None:self.model['scrap']['lottery']=dialog.result;self.status.set('Lottery changes staged. Save changes to install them.')

    def load_preset(self):
        import recipe_file as files,recipe_viewer
        path=filedialog.askopenfilename(parent=self.root,title='Load merchant / Salvage preset',filetypes=[('Merchant / recipe files','*'+files.EXT)])
        if not path:return
        try:
            opened=recipe_viewer.unlock(self.root,Path(path))
            if opened is None:return
            book,_,_=opened;candidate=core.model_from(book);core.validate(candidate,self.session.catalog)
            self.store_rule();self.model=candidate;self.name.set(book['recipe-book']['name']);self.refresh_stock();self.refresh_rules(0 if self.rules else None)
            for key,value in files.features_from(book).items():self.features[key].set(value)
            self.market_catalog=deepcopy(book.get('market-catalog'))
            import market_data
            configuration=market_data.settings(book.get('market',{}));self.market_runtime_enabled=configuration['enabled']
            for key,var in self.market_vars.items():var.set(str(configuration[key]))
            self.feature_changed()
            self.status.set('Preset loaded into the draft. Save changes to apply it. The supplied preset file is preserved.')
        except (ValueError,OSError) as error:self.error(error)

    def open_file(self):
        import recipe_viewer
        recipe_viewer.open_file(self.root)

    def export_file(self):
        try:
            import recipe_file as files
            import recipe_viewer
            self.store_rule();book=files.make_book(self.model,self.session.catalog,self.name.get(),getattr(self.session,'document',{}).get('town-vendor',{}).get('enabled',True),extras=self.market_values(),features=self.feature_values())
            default=self.session.mod/files.RELATIVE
            if hasattr(self.session,'recipe_file'):default.parent.mkdir(parents=True,exist_ok=True)
            path=filedialog.asksaveasfilename(parent=self.root,title='Export merchant / recipe file',defaultextension=files.EXT,
                initialdir=default.parent,initialfile=default.name,filetypes=[('Merchant / recipe files','*'+files.EXT)])
            if not path:return
            result=recipe_viewer.save_dialog(self.root,Path(path),book)
            if result is None:return
            if files.active_mod(path) and hasattr(self.session,'recipe_file'):
                self.session=core.Session(self.session.mod)
            self.status.set('File saved. The plugin loads d2rloader/config/custom-town-merchant-salvager/shop-and-salvage.curator after restarting D2RLoader.')
        except (ValueError,OSError,RuntimeError) as error:self.error(error)

    def refresh_rules(self,index=None):
        self.loading_rule=True;self.rule_view.delete(*self.rule_view.get_children())
        for i,rule in enumerate(self.rules):self.rule_view.insert('','end',iid=str(i),values=(rule['id'],))
        if index is not None and 0<=index<len(self.rules):self.rule_view.selection_set(str(index));self.load_rule(index)
        else:
            self.selected_rule=None;self.draft_outputs=[];self.draft_original=None
            for var in self.rule_vars.values():var.set('')
            for var in self.quality_vars.values():var.set(False)
            self.refresh_outputs()
        self.loading_rule=False

    def load_rule(self,index):
        self.selected_rule=index;rule=self.rules[index]
        for key in ('id','codes','types','failure_chance_percent','output_mode','rolls'):
            value=rule.get(key,{'codes':[],'types':[],'failure_chance_percent':0,'output_mode':'independent','rolls':1}.get(key,''))
            self.rule_vars[key].set(', '.join(value) if isinstance(value,list) else str(value))
        for number,var in self.quality_vars.items():var.set(number in rule.get('qualities',[]))
        self.draft_outputs=deepcopy(rule['outputs']);self.refresh_outputs();self.draft_original=self.rule_form()

    def rule_form(self):
        return {'id':self.rule_vars['id'].get().strip(),'codes':[s.strip() for s in self.rule_vars['codes'].get().split(',') if s.strip()],
              'types':[s.strip() for s in self.rule_vars['types'].get().split(',') if s.strip()],
              'qualities':[n for n,var in self.quality_vars.items() if var.get()],
              'failure_chance_percent':float(self.rule_vars['failure_chance_percent'].get()),
              'output_mode':self.rule_vars['output_mode'].get(),'rolls':int(self.rule_vars['rolls'].get()),'outputs':deepcopy(self.draft_outputs)}

    def store_rule(self):
        self.model['scrap']['enabled']=self.scrap_enabled.get()
        if self.selected_rule is None:return
        rule=self.rule_form()
        if rule==self.draft_original:return
        candidate=deepcopy(self.model);candidate['scrap']['rules'][self.selected_rule]=rule
        core.validate(candidate,self.session.catalog);self.model=candidate

    def select_rule(self,_):
        if self.loading_rule:return
        selected=self.rule_view.selection()
        if not selected:return
        index=int(selected[0])
        if index==self.selected_rule:return
        try:self.store_rule();self.load_rule(index)
        except ValueError as error:
            self.error(error)
            if self.selected_rule is not None:self.rule_view.selection_set(str(self.selected_rule))

    def apply_rule(self):
        try:self.store_rule();self.refresh_rules(self.selected_rule);self.status.set('Rule applied to the draft. Save changes to update the mod.')
        except ValueError as error:self.error(error)

    def add_rule(self):
        try:self.store_rule()
        except ValueError as error:self.error(error);return
        ids={r['id'] for r in self.rules};number=1
        while f'rule-{number}' in ids:number+=1
        self.rules.append({'id':f'rule-{number}','types':['weap','armo'],'failure_chance_percent':0,'output_mode':'independent','rolls':1,'outputs':[{'code':'r01','quality':2,'quantity_min':1,'quantity_max':1,'chance_percent':100,'weight':1,'item_level':1}]})
        self.refresh_rules(len(self.rules)-1)

    def remove_rule(self):
        if self.selected_rule is not None:
            index=self.selected_rule;self.rules.pop(index);self.refresh_rules(min(index,len(self.rules)-1) if self.rules else None)

    def move_rule(self,direction):
        try:self.store_rule()
        except ValueError as error:self.error(error);return
        index=self.selected_rule
        if index is not None and 0<=index+direction<len(self.rules):
            self.rules[index],self.rules[index+direction]=self.rules[index+direction],self.rules[index];self.refresh_rules(index+direction)

    def choose_inputs(self):
        if self.selected_rule is None:return
        picker=Picker(self.root,self.session.catalog,True);self.wait_window(picker)
        if picker.result:self.rule_vars['codes'].set(', '.join(picker.result))

    def refresh_outputs(self):
        self.output_view.delete(*self.output_view.get_children())
        for i,row in enumerate(self.draft_outputs):
            item=self.session.catalog.get(row['code']);lo=row.get('quantity_min',1);hi=row.get('quantity_max',lo)
            self.output_view.insert('','end',iid=str(i),values=(item.name if item else '?',row['code'],core.QUALITIES[row.get('quality',2)],str(lo) if lo==hi else f'{lo}–{hi}',row.get('chance_percent',100),row.get('weight',1),row.get('item_level',1)))

    def add_output(self):
        if self.selected_rule is None:return
        dialog=ItemDialog(self.root,self.session.catalog,{'code':'r01'});self.wait_window(dialog)
        if dialog.result:self.draft_outputs.append(dialog.result);self.refresh_outputs()

    def edit_output(self):
        selected=self.output_view.selection()
        if len(selected)!=1:return
        i=int(selected[0]);dialog=ItemDialog(self.root,self.session.catalog,self.draft_outputs[i]);self.wait_window(dialog)
        if dialog.result:self.draft_outputs[i]=dialog.result;self.refresh_outputs()

    def remove_output(self):
        selected=set(map(int,self.output_view.selection()));self.draft_outputs=[r for i,r in enumerate(self.draft_outputs) if i not in selected];self.refresh_outputs()

    def error(self,error):messagebox.showerror('Check merchant settings',str(error),parent=self.root)

    def save(self):
        try:
            self.store_rule();_,warnings=self.session.plan(self.model,self.name.get())
            if warnings and not messagebox.askyesno('Review settings','\n\n'.join(warnings)+'\n\nSave these settings?',parent=self.root):return False
            backup,_=self.session.save(self.model,self.name.get(),self.feature_values(),self.market_values())
            if self.selected_rule is not None:self.draft_original=self.rule_form()
            self.status.set('Saved. Restart D2RLoader to use these settings.'+(' Backup: '+backup.name if backup else ' No files changed.'))
            return True
        except (ValueError,OSError,RuntimeError) as error:self.error(error);return False

    def close(self):
        try:self.store_rule();changed=self.model!=self.session.model or self.name.get()!=self.session.name or bool(getattr(self.session,'appearance_plan',{}))
        except ValueError:changed=True
        if changed:
            answer=messagebox.askyesnocancel('Unsaved changes','Save changes before closing?',parent=self.root)
            if answer is None:return
            if answer and not self.save():return
        self.root.destroy()


def installed_mod():
    import sys
    location=Path(sys.executable).resolve() if getattr(sys,'frozen',False) else Path(__file__).resolve()
    return location.parents[3]


def main():
    parser=argparse.ArgumentParser(description='Edit The Curator stock and Salvage rules.');parser.add_argument('--mod',type=Path);args=parser.parse_args()
    try:ctypes.windll.user32.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))
    except (AttributeError,OSError):pass
    root=tk.Tk();root.title('Custom Town Merchant/Salvager — Creator');root.geometry('1330x850');root.minsize(1120,750)
    style=ttk.Style(root)
    if 'vista' in style.theme_names():style.theme_use('vista')
    root.option_add('*Font',('Segoe UI',10));style.configure('Treeview',rowheight=27)
    mod=args.mod
    if mod is None:
        installed=installed_mod()
        if (installed/'d2rloader/config'/core.CONFIG_NAME).is_file():mod=installed
        else:
            selected=filedialog.askdirectory(title='Choose the mod folder containing d2rloader',parent=root)
            if not selected:root.destroy();return
            mod=Path(selected)
    try:Editor(root,core.Session(mod))
    except (ValueError,OSError,RuntimeError) as error:messagebox.showerror('Could not open merchant settings',str(error),parent=root);root.destroy();return
    root.mainloop()


if __name__=='__main__':main()
