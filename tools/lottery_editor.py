"""Edit pooled rewards inside the creator; never saves outside its parent. MIT, MadMike."""
from copy import deepcopy
import json,tkinter as tk
from tkinter import ttk,messagebox,simpledialog
import lottery

class Editor(tk.Toplevel):
    def __init__(self,parent,value,catalog):
        super().__init__(parent);self.title('Lottery rewards');self.geometry('1150x750');self.minsize(900,600)
        self.value=deepcopy(value);self.catalog=catalog;self.result=None;self.nodes={};self.selected=None
        self.columnconfigure(0,weight=1);self.rowconfigure(1,weight=1)
        top=ttk.Frame(self,padding=12);top.grid(row=0,column=0,sticky='ew')
        self.enabled=tk.BooleanVar(value=self.value.get('enabled',True));ttk.Checkbutton(top,text='Enable lottery for non-quest Unique/Set inputs',variable=self.enabled).pack(side='left')
        ttk.Label(top,text='Failure %').pack(side='left',padx=(20,6));self.failure=tk.StringVar(value=str(self.value['failure_chance_percent']));ttk.Entry(top,textvariable=self.failure,width=7).pack(side='left')
        panes=ttk.Panedwindow(self,orient='horizontal');panes.grid(row=1,column=0,sticky='nsew',padx=12)
        left=ttk.Frame(panes);right=ttk.Frame(panes,padding=(15,0));panes.add(left,weight=3);panes.add(right,weight=2)
        left.columnconfigure(0,weight=1);left.rowconfigure(0,weight=1)
        self.tree=ttk.Treeview(left,columns=('weight','code'),show='tree headings',selectmode='browse');self.tree.heading('#0',text='Mode / pool / group / prize');self.tree.column('#0',width=330);self.tree.heading('weight',text='Weight');self.tree.column('weight',width=80);self.tree.heading('code',text='Code');self.tree.column('code',width=65)
        self.tree.grid(row=0,column=0,sticky='nsew');scroll=ttk.Scrollbar(left,orient='vertical',command=self.tree.yview);scroll.grid(row=0,column=1,sticky='ns');self.tree.configure(yscrollcommand=scroll.set)
        self.tree.bind('<<TreeviewSelect>>',self.select)
        self.label=ttk.Label(right,text='Select a pool or prize to edit.',wraplength=390);self.label.grid(row=0,column=0,columnspan=2,sticky='w',pady=(0,12))
        self.vars={};self.entries={}
        for row,key in enumerate(['id','weight','count_weights','name','code','quality','item_level','quantity_min','quantity_max','record_id','record_key'],1):
            ttk.Label(right,text=key.replace('_',' ').title()).grid(row=row,column=0,sticky='w',padx=(0,8),pady=4)
            var=tk.StringVar();entry=ttk.Entry(right,textvariable=var,width=29);entry.grid(row=row,column=1,sticky='ew');self.vars[key]=var;self.entries[key]=entry
        ttk.Button(right,text='Apply selected changes',command=self.apply).grid(row=12,column=0,columnspan=2,sticky='ew',pady=12)
        ttk.Button(right,text='Add prize to selected group',command=self.add).grid(row=13,column=0,columnspan=2,sticky='ew')
        ttk.Button(right,text='Remove selected prize',command=self.remove).grid(row=14,column=0,columnspan=2,sticky='ew',pady=8)
        ttk.Label(right,text='Weights are relative within their parent. Exact unique/set record IDs and keys must match the mod’s tables. Apply a selection before choosing another.',wraplength=390,foreground='#555555').grid(row=15,column=0,columnspan=2,sticky='w',pady=8)
        bottom=ttk.Frame(self,padding=12);bottom.grid(row=2,column=0,sticky='ew');ttk.Button(bottom,text='Use lottery changes',command=self.accept).pack(side='right');ttk.Button(bottom,text='Cancel',command=self.destroy).pack(side='right',padx=10)
        ttk.Label(bottom,text='Changes are staged. Save in the main creator to write the file.').pack(side='left')
        self.populate();self.transient(parent);self.grab_set()
    def populate(self):
        self.tree.delete(*self.tree.get_children());self.nodes={};counter=0
        def put(parent,row,kind,container):
            nonlocal counter
            iid=str(counter);counter+=1;self.nodes[iid]=(row,kind,container)
            self.tree.insert(parent,'end',iid=iid,text=row.get('name',row.get('id','')),values=(row.get('weight',1),row.get('code','')),open=kind=='mode');return iid
        for mode in self.value['modes']:
            m=put('',mode,'mode',self.value['modes'])
            for pool in mode['pools']:
                p=put(m,pool,'pool',mode['pools'])
                for group in pool['groups']:
                    g=put(p,group,'group',pool['groups'])
                    for prize in group['prizes']:put(g,prize,'prize',group['prizes'])
    def select(self,_=None):
        selection=self.tree.selection()
        if not selection:return
        self.selected=selection[0];row,kind,_=self.nodes[self.selected];self.label.configure(text=kind.title()+': '+row.get('name',row.get('id','')))
        for key,var in self.vars.items():
            var.set(', '.join(map(str,row[key])) if key=='count_weights' and key in row else str(row.get(key,'')))
            self.entries[key].configure(state='normal' if key in row or kind=='prize' and key in ['record_id','record_key'] else 'disabled')
    def apply(self):
        if self.selected is None:return True
        row,kind,_=self.nodes[self.selected];before=deepcopy(row)
        try:
            for key,var in self.vars.items():
                if self.entries[key].cget('state')=='disabled':continue
                value=var.get().strip()
                if key=='count_weights':row[key]=[int(x.strip()) for x in value.split(',')]
                elif key in ['weight','quality','item_level','quantity_min','quantity_max','record_id']:
                    if value:row[key]=int(value)
                    else:row.pop(key,None)
                elif value:row[key]=value
                else:row.pop(key,None)
            lottery.validate(self.value,self.catalog)
            self.tree.item(self.selected,text=row.get('name',row.get('id','')),values=(row.get('weight',1),row.get('code','')));return True
        except ValueError as error:
            row.clear();row.update(before);messagebox.showerror('Check lottery reward',str(error),parent=self);return False
    def add(self):
        if self.selected is None:return
        row,kind,container=self.nodes[self.selected]
        if kind=='prize':container=container
        elif kind=='group':container=row['prizes']
        else:messagebox.showinfo('Choose a group','Select a reward group before adding a prize.',parent=self);return
        import merchant_editor as ui
        dialog=ui.ItemDialog(self,self.catalog,{'code':'r01'});self.wait_window(dialog)
        if not dialog.result:return
        p=dialog.result;prize={k:v for k,v in p.items() if k in ['code','quality','item_level','quantity_min','quantity_max','weight']};prize['name']=self.catalog[p['code']].name
        if p['quality'] in [5,7]:
            record=simpledialog.askinteger('Exact unique/set record','Record ID from the mod’s UniqueItems/SetItems table:',parent=self,minvalue=0,maxvalue=100000)
            key=simpledialog.askstring('Exact record key','Exact index/name key from that record:',parent=self)
            if record is None or not key:return
            prize.update(record_id=record,record_key=key)
        container.append(prize)
        try:lottery.validate(self.value,self.catalog)
        except ValueError as error:container.remove(prize);messagebox.showerror('Check reward',str(error),parent=self);return
        self.selected=None;self.populate()
    def remove(self):
        if self.selected is None:return
        row,kind,container=self.nodes[self.selected]
        if kind!='prize':return
        if len(container)==1:messagebox.showinfo('Keep one prize','A reward group must contain at least one prize.',parent=self);return
        container.remove(row);self.selected=None;self.populate()
    def accept(self):
        if not self.apply():return
        try:
            self.value['enabled']=self.enabled.get();self.value['failure_chance_percent']=float(self.failure.get());lottery.validate(self.value,self.catalog)
            self.result=self.value;self.destroy()
        except ValueError as error:messagebox.showerror('Check lottery settings',str(error),parent=self)
