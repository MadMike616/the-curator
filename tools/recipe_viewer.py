"""Read and edit portable recipe files without changing another mod. MIT, MadMike."""
from pathlib import Path
from copy import deepcopy
from types import SimpleNamespace
import argparse,tkinter as tk
from tkinter import ttk,messagebox,filedialog,simpledialog
import editor_core as core
import recipe_file as files

def unlock(parent,path):
    try:return files.read(path)
    except files.PasswordRequired:pass
    while True:
        password=simpledialog.askstring('Open protected recipe file','Password:',show='*',parent=parent)
        if password is None:return None
        try:return files.read(path,password)
        except ValueError as error:messagebox.showerror('Could not open recipe file',str(error),parent=parent)

class Protection(simpledialog.Dialog):
    def __init__(self,parent,protected=False,reusable=False):
        self.initial=protected;self.reusable=reusable;self.result=None
        super().__init__(parent,title='Recipe file protection')
    def body(self,master):
        self.protected=tk.BooleanVar(value=self.initial);self.password=tk.StringVar();self.confirm=tk.StringVar()
        ttk.Checkbutton(master,text='Protect with a password',variable=self.protected,command=self.toggle).grid(row=0,column=0,columnspan=2,sticky='w',pady=8)
        self.entries=[]
        for row,(label,var) in enumerate([('Password',self.password),('Confirm password',self.confirm)],1):
            ttk.Label(master,text=label).grid(row=row,column=0,sticky='w',padx=(0,12),pady=5)
            entry=ttk.Entry(master,textvariable=var,show='*',width=32);entry.grid(row=row,column=1);self.entries.append(entry)
        note='No password: anyone can open it with the program.\nPassword: at least 12 characters; share the password separately.'
        if self.reusable:note+='\nLeave both fields empty to keep the current password.'
        ttk.Label(master,text=note).grid(row=3,column=0,columnspan=2,sticky='w',pady=10);self.toggle()
    def toggle(self):
        for e in self.entries:e.configure(state='normal' if self.protected.get() else 'disabled')
    def validate(self):
        if self.protected.get():
            value=self.password.get()
            if value!=self.confirm.get() or not (self.reusable and not value) and not 12<=len(value)<=1024:
                messagebox.showerror('Check password','Passwords must match and contain at least 12 characters.',parent=self);return False
        return True
    def apply(self):self.result=(self.protected.get(),self.password.get())

def save_dialog(parent,path,book,reuse=None,expected=None):
    dialog=Protection(parent,protected=reuse is not None,reusable=reuse is not None)
    if dialog.result is None:return None
    protected,password=dialog.result
    return files.save(path,book,password if protected else '',reuse if protected and not password else None,expected)

def describe(book,entry):
    if 'market' in entry:
        value=entry['market'];return f"Market: {len(value['entries']):,} item templates and {len(value['currencies'])} payment currencies.\n\nEdit Market settings or import/export its source in the Market tab. Definitions are compressed independently and loaded on first Market use."
    if 'lottery' in entry:
        import lottery
        r=entry['rule'];names=r.get('uniques',[])+r.get('sets',[])
        return r['id']+'\n'+('Specific items: '+', '.join(names) if names else 'Qualities: '+', '.join(core.QUALITIES[q] for q in r.get('qualities',[])) if r.get('qualities') else 'All matching non-quest items')+'\nFirst matching recipe wins; broader recipes below handle remaining items.\n\n'+lottery.summary(entry['lottery'])
    r=entry['rule'];catalog=files.validate_book(book);failure=float(r.get('failure_chance_percent',0));mode=r.get('output_mode','independent');rolls=r.get('rolls',1)
    lines=[r['id'],f"Failure: {failure:g}% — destroys the entire input and socket contents.",f"Mode: {mode}; weighted draws: {rolls}.",
      'Quest items are protected. Only the first matching rule handles an item.','', 'Possible rewards:']
    weight=sum(o.get('weight',1) for o in r['outputs'])
    for o in r['outputs']:
        chance=o.get('chance_percent',100)/100 if mode=='independent' else 1-(1-o.get('weight',1)/weight)**rolls
        chance*=1-failure/100;lo=o.get('quantity_min',1);hi=o.get('quantity_max',lo)
        copies=str(lo) if lo==hi else f'{lo}–{hi}';name=o.get('record_key',catalog[o['code']].name)
        basis=f"{o.get('chance_percent',100):g}% after the failure check" if mode=='independent' else f"weight {o.get('weight',1)}/{weight}; copies per selected draw"
        lines += [f"• {copies} × {name} [{o['code']}], {core.QUALITIES[o.get('quality',2)]}, level {o.get('item_level',1)}",
          f'  {basis}; chance of at least one per input: {chance*100:.4g}%.']
    lines += ['', 'Effective matching inputs (after rule order and quality filters):']
    groups={}
    for code,name,q in entry['inputs']:groups.setdefault((code,name),[]).append(core.QUALITIES[q])
    for (code,name),qualities in groups.items():lines.append(f"{name} [{code}] — {', '.join(qualities)}")
    if not groups:lines.append('None: this rule is shadowed, protected, or matches no current item.')
    return '\n'.join(lines)

class Viewer(tk.Toplevel):
    def __init__(self,parent,path,opened):
        super().__init__(parent);self.path=Path(path);self.book,self.key,self.salt=opened
        self.loaded=self.path.read_bytes()
        self.title('Custom Town Merchant/Salvager — Recipe file');self.geometry('1080x760');self.minsize(850,600)
        self.columnconfigure(1,weight=1);self.rowconfigure(2,weight=1)
        self.heading=ttk.Label(self,text=f"{self.book['recipe-book']['name']} — {self.path.name}",font=('Segoe UI',13,'bold'));self.heading.grid(row=0,column=0,columnspan=2,sticky='w',padx=15,pady=12)
        bar=ttk.Frame(self);bar.grid(row=1,column=0,columnspan=2,sticky='ew',padx=15,pady=(0,10))
        ttk.Button(bar,text='Edit file…',command=self.edit).pack(side='left')
        self.unlock_button=ttk.Button(bar,text='Unlock for this Windows account',command=self.enable)
        if files.active_mod(self.path) and self.key:self.unlock_button.pack(side='left',padx=10)
        self.protection=ttk.Label(bar,text='Password protected' if self.key else 'No password');self.protection.pack(side='right')
        self.rules=ttk.Treeview(self,columns=('Rule',),show='headings',selectmode='browse');self.rules.heading('Rule',text='Configured rules');self.rules.column('Rule',width=260)
        self.rules.grid(row=2,column=0,sticky='nsew',padx=(15,5),pady=(0,15));self.text=tk.Text(self,wrap='word',state='disabled',width=80)
        scroll=ttk.Scrollbar(self,orient='vertical',command=self.text.yview);self.text.configure(yscrollcommand=scroll.set)
        self.text.grid(row=2,column=1,sticky='nsew',pady=(0,15));scroll.grid(row=2,column=2,sticky='ns',padx=(0,15),pady=(0,15))
        self.entries=files.outcomes(self.book)
        for i,e in enumerate(self.entries):self.rules.insert('','end',iid=str(i),values=(e['rule']['id'],))
        self.rules.bind('<<TreeviewSelect>>',self.select)
        if self.entries:self.rules.selection_set('0');self.select()
    def select(self,_=None):
        selected=self.rules.selection()
        if selected:
            self.text.configure(state='normal');self.text.delete('1.0','end');self.text.insert('1.0',describe(self.book,self.entries[int(selected[0])]))
            self.text.configure(state='disabled')
    def enable(self):
        try:
            if self.path.read_bytes()!=self.loaded:raise files.FileError('This file changed since opening. Reopen it before unlocking.')
            if self.key is not None:
                raw=self.path.read_bytes();p=files.key_path(self.path);plan={p:files.cache_bytes(raw,self.key)}
                core.commit(files.active_mod(self.path),plan,{self.path:self.loaded,p:p.read_bytes() if p.is_file() else None})
            messagebox.showinfo('Recipe file ready','The plugin will read this file after restarting D2RLoader.',parent=self)
        except (ValueError,OSError,RuntimeError) as error:messagebox.showerror('Could not enable file',str(error),parent=self)
    def edit(self):
        import merchant_editor as ui
        root=tk.Toplevel(self);session=SimpleNamespace(model=core.model_from(self.book),catalog=files.validate_book(self.book),name=self.book['recipe-book']['name'],mod=Path('Recipe file'),document=self.book)
        owner=self
        class FileEditor(ui.Editor):
            def save(editor):
                try:
                    editor.store_rule();book=files.make_book(editor.model,session.catalog,editor.name.get(),owner.book.get('town-vendor',{}).get('enabled',True),extras=editor.market_values(),features=editor.feature_values())
                    result=save_dialog(root,owner.path,book,(owner.key,owner.salt) if owner.key else None,owner.loaded)
                    if result is None:return False
                    owner.book=book;owner.key,owner.salt=result;session.model=deepcopy(editor.model);session.name=editor.name.get()
                    owner.loaded=owner.path.read_bytes()
                    owner.heading.configure(text=f"{book['recipe-book']['name']} — {owner.path.name}");owner.protection.configure(text='Password protected' if owner.key else 'No password')
                    if files.active_mod(owner.path) and owner.key:owner.unlock_button.pack(side='left',padx=10)
                    else:owner.unlock_button.pack_forget()
                    owner.entries=files.outcomes(book);owner.rules.delete(*owner.rules.get_children())
                    for i,entry in enumerate(owner.entries):owner.rules.insert('','end',iid=str(i),values=(entry['rule']['id'],))
                    if owner.entries:owner.rules.selection_set('0');owner.select()
                    editor.status.set('Recipe file saved. Restart D2RLoader if this is the active mod file.');return True
                except (ValueError,OSError,RuntimeError) as error:editor.error(error);return False
        root.title('Edit merchant / recipe file');root.geometry('1330x850');root.minsize(1120,750)
        editor=FileEditor(root,session);editor.status.set('Editing this portable file. Saving a standalone copy does not change a mod; active files require a restart.')

def open_file(parent,path=None):
    if not path:path=filedialog.askopenfilename(parent=parent,title='Open merchant / recipe file',filetypes=[('Merchant / recipe files','*'+files.EXT)])
    if not path:return
    try:
        opened=unlock(parent,Path(path))
        if opened:Viewer(parent,path,opened)
    except (ValueError,OSError,RuntimeError) as error:messagebox.showerror('Could not open file',str(error),parent=parent)

def main():
    parser=argparse.ArgumentParser();parser.add_argument('file',nargs='?',type=Path);args=parser.parse_args()
    root=tk.Tk();root.title('Custom Town Merchant/Salvager — Files');root.geometry('520x220')
    ttk.Label(root,text='Merchant / recipe files',font=('Segoe UI',16,'bold')).pack(pady=18)
    ttk.Button(root,text='Open file…',command=lambda:open_file(root)).pack(pady=8)
    ttk.Label(root,text='Open a file, inspect every possible reward, or edit its tabs and recipes.').pack(padx=15,pady=12)
    if args.file:root.after(50,lambda:open_file(root,args.file))
    root.mainloop()
if __name__=='__main__':main()
