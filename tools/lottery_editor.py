"""Edit pooled rewards inside the creator; never saves outside its parent. MIT, MadMike."""
from copy import deepcopy
import json,tkinter as tk
from tkinter import ttk,messagebox,simpledialog
import lottery

class Form(ttk.Frame):
    def __init__(self,parent,value,catalog,*,recipe_controls=True):
        super().__init__(parent)
        self.value=deepcopy(value);self.catalog=catalog;self.result=None;self.nodes={};self.selected=None
        self.columnconfigure(0,weight=1);self.rowconfigure(1,weight=1)
        top=ttk.Frame(self,padding=12);top.grid(row=0,column=0,sticky='ew')
        self.enabled=tk.BooleanVar(value=self.value.get('enabled',True));ttk.Checkbutton(top,text='Enable this salvage recipe',variable=self.enabled).pack(side='left')
        ttk.Label(top,text='Failure %').pack(side='left',padx=(20,6));self.failure=tk.StringVar(value=str(self.value['failure_chance_percent']));ttk.Entry(top,textvariable=self.failure,width=7).pack(side='left')
        if not recipe_controls:top.grid_remove()
        panes=ttk.Panedwindow(self,orient='horizontal');panes.grid(row=1,column=0,sticky='nsew',padx=12)
        left=ttk.Frame(panes);right_host=ttk.Frame(panes,padding=(15,0));panes.add(left,weight=3);panes.add(right_host,weight=2)
        right_host.columnconfigure(0,weight=1);right_host.rowconfigure(0,weight=1)
        canvas=tk.Canvas(right_host,highlightthickness=0,borderwidth=0);canvas.grid(row=0,column=0,sticky='nsew')
        scrollbar=ttk.Scrollbar(right_host,orient='vertical',command=canvas.yview);scrollbar.grid(row=0,column=1,sticky='ns');canvas.configure(yscrollcommand=scrollbar.set)
        right=ttk.Frame(canvas);window=canvas.create_window(0,0,anchor='nw',window=right)
        right.bind('<Configure>',lambda _:canvas.configure(scrollregion=canvas.bbox('all')))
        canvas.bind('<Configure>',lambda event:canvas.itemconfigure(window,width=event.width))
        right.columnconfigure(1,weight=1)
        left.columnconfigure(0,weight=1);left.rowconfigure(0,weight=1)
        self.tree=ttk.Treeview(left,columns=('weight','code'),show='tree headings',selectmode='browse');self.tree.heading('#0',text='Possible rewards');self.tree.column('#0',width=250);self.tree.heading('weight',text='Weight');self.tree.column('weight',width=65);self.tree.heading('code',text='Code');self.tree.column('code',width=60)
        self.tree.grid(row=0,column=0,sticky='nsew');scroll=ttk.Scrollbar(left,orient='vertical',command=self.tree.yview);scroll.grid(row=0,column=1,sticky='ns');self.tree.configure(yscrollcommand=scroll.set)
        self.tree.bind('<<TreeviewSelect>>',self.select)
        self.label=ttk.Label(right,text='Select a reward or group to edit.',wraplength=330);self.label.grid(row=0,column=0,columnspan=2,sticky='w',pady=(0,12))
        self.vars={};self.entries={};self.field_labels={}
        for row,key in enumerate(['id','weight','count_weights','name','code','quality','item_level','quantity_min','quantity_max','record_id','record_key'],1):
            label=ttk.Label(right,text={'id':'Group name','weight':'Relative chance','count_weights':'Chances for 1, 2, 3… rewards','quantity_min':'Minimum copies','quantity_max':'Maximum copies'}.get(key,key.replace('_',' ').title()));label.grid(row=row,column=0,sticky='w',padx=(0,8),pady=4);self.field_labels[key]=label
            var=tk.StringVar();entry=ttk.Entry(right,textvariable=var,width=29);entry.grid(row=row,column=1,sticky='ew');self.vars[key]=var;self.entries[key]=entry
        ttk.Button(right,text='Apply selected changes',command=self.apply).grid(row=12,column=0,columnspan=2,sticky='ew',pady=12)
        ttk.Button(right,text='Change reward item…',command=self.change_item).grid(row=16,column=0,columnspan=2,sticky='ew',pady=4)
        ttk.Button(right,text='Add prize to selected group',command=self.add).grid(row=13,column=0,columnspan=2,sticky='ew')
        ttk.Button(right,text='Remove selected prize',command=self.remove).grid(row=14,column=0,columnspan=2,sticky='ew',pady=8)
        ttk.Label(right,text='A larger weight makes a choice more common within its group. Reward edits are included when you use Save changes.',wraplength=330,foreground='#555555').grid(row=15,column=0,columnspan=2,sticky='w',pady=8)
        self.populate()
        first=self.tree.get_children()
        if first:self.tree.selection_set(first[0]);self.select()
    def populate(self):
        self.tree.delete(*self.tree.get_children());self.nodes={};counter=0
        def put(parent,row,kind,container):
            nonlocal counter
            iid=str(counter);counter+=1;self.nodes[iid]=(row,kind,container)
            self.tree.insert(parent,'end',iid=iid,text=row.get('name',row.get('id','')),values=(row.get('weight',1),row.get('code','')),open=kind in ('mode','pool'));return iid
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
        if selection[0]==self.selected:return
        if self.selected is not None and not self.apply():
            self.tree.selection_set(self.selected);return
        self.selected=selection[0];row,kind,_=self.nodes[self.selected];self.label.configure(text=('Reward' if kind=='prize' else 'Reward group')+': '+row.get('name',row.get('id','')))
        for key,var in self.vars.items():
            var.set(', '.join(map(str,row[key])) if key=='count_weights' and key in row else str(row.get(key,'')))
            self.entries[key].configure(state='normal' if key in row or kind=='prize' and key in ['record_id','record_key'] else 'disabled')
            visible=key in row and key not in ('code','quality','record_id','record_key')
            (self.entries[key].grid if visible else self.entries[key].grid_remove)();(self.field_labels[key].grid if visible else self.field_labels[key].grid_remove)()
            if key in ('code','quality','record_id','record_key'):self.entries[key].configure(state='disabled')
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
            row.clear();row.update(before);messagebox.showerror('Check salvage reward',str(error),parent=self);return False
    def add(self):
        if self.selected is None:return
        if not self.apply():return
        row,kind,container=self.nodes[self.selected]
        if kind=='prize':container=container
        elif kind=='group':container=row['prizes']
        else:messagebox.showinfo('Choose a group','Select a reward group before adding a prize.',parent=self);return
        import merchant_editor as ui
        dialog=ui.ItemDialog(self,self.catalog,{'code':'r01'},pooled=True);self.wait_window(dialog)
        if not dialog.result:return
        p=dialog.result;prize={k:v for k,v in p.items() if k in ['code','quality','item_level','quantity_min','quantity_max','weight','record_id','record_key']};prize['name']=ui.reward_name(self,p,self.catalog)
        container.append(prize)
        try:lottery.validate(self.value,self.catalog)
        except ValueError as error:container.remove(prize);messagebox.showerror('Check reward',str(error),parent=self);return
        self.selected=None;self.populate()
    def change_item(self):
        if self.selected is None or self.nodes[self.selected][1]!='prize':return
        if not self.apply():return
        row,_,_=self.nodes[self.selected]
        import merchant_editor as ui
        dialog=ui.ItemDialog(self,self.catalog,row,pooled=True);self.wait_window(dialog)
        if not dialog.result:return
        before=deepcopy(row);row.clear();row.update({k:v for k,v in dialog.result.items() if k!='chance_percent'});row['name']=ui.reward_name(self,row,self.catalog)
        try:lottery.validate(self.value,self.catalog)
        except ValueError as error:row.clear();row.update(before);messagebox.showerror('Check salvage reward',str(error),parent=self);return
        iid=self.selected;self.selected=None;self.tree.selection_set(iid);self.select();self.tree.item(iid,text=row['name'],values=(row.get('weight',1),row['code']))
    def remove(self):
        if self.selected is None:return
        row,kind,container=self.nodes[self.selected]
        if kind!='prize':return
        if len(container)==1:messagebox.showinfo('Keep one prize','A reward group must contain at least one prize.',parent=self);return
        container.remove(row);self.selected=None;self.populate()
    def commit(self):
        if not self.apply():raise ValueError('Correct the selected salvage reward before continuing.')
        candidate=deepcopy(self.value);candidate['enabled']=self.enabled.get();candidate['failure_chance_percent']=float(self.failure.get())
        lottery.validate(candidate,self.catalog);self.value['enabled']=candidate['enabled'];self.value['failure_chance_percent']=candidate['failure_chance_percent']
        return deepcopy(self.value)

class Editor(tk.Toplevel):
    """Compatibility wrapper for callers that request a separate rewards window."""
    def __init__(self,parent,value,catalog):
        super().__init__(parent);self.title('Salvage rewards');self.geometry('1150x750');self.minsize(900,600);self.result=None
        self.columnconfigure(0,weight=1);self.rowconfigure(0,weight=1)
        self.form=Form(self,value,catalog);self.form.grid(row=0,column=0,sticky='nsew')
        bottom=ttk.Frame(self,padding=12);bottom.grid(row=1,column=0,sticky='ew')
        ttk.Button(bottom,text='Use changes',command=self.accept).pack(side='right');ttk.Button(bottom,text='Cancel',command=self.destroy).pack(side='right',padx=10)
        self.transient(parent);self.grab_set()
    def accept(self):
        try:self.result=self.form.commit();self.destroy()
        except ValueError as error:messagebox.showerror('Check salvage rewards',str(error),parent=self)
