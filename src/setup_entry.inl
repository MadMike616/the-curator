// Copyright (c) 2026 MadMike. MIT. Included only by setup.cpp.
#ifdef CURATOR_SETUP_TESTING
using SetupWriteHook=void(*)(const Edit&,std::size_t,bool);
SetupWriteHook WriteHook{};
#endif
void Apply(const Location& location,const std::vector<Edit>& edits) {
    if(edits.empty())return;
    for(const auto& edit:edits)if(Read(edit.root,edit.relative)!=edit.before)Data::Fail("a setup input changed while the merge was prepared");
    const auto backup=fs::path(BackupFiles)/(std::to_wstring(GetTickCount64())+L"-"+std::to_wstring(GetCurrentProcessId()));
    if(Checked(location.root,backup)!=Missing)Data::Fail("backup folder already exists; retry setup");
    Json manifest=Json::array();
    for(std::size_t i=0;i<edits.size();++i){const auto& edit=edits[i];const auto saved=std::to_wstring(i)+L"-"+edit.relative.filename().native();
        if(edit.before)Write(location.root,backup/saved,edit.before);
        manifest.push_back({{"original",(edit.root/edit.relative).generic_string()},{"backup",edit.before?Json(fs::path(saved).generic_string()):Json(nullptr)}});
    }
    Write(location.root,backup/L"manifest.json",manifest.dump(2)+"\n");
    std::size_t applied{};
    try {
        for(std::size_t i=0;i<edits.size();++i){const auto& edit=edits[i];
            if(Read(edit.root,edit.relative)!=edit.before)Data::Fail("a setup file changed before commit");
#ifdef CURATOR_SETUP_TESTING
            if(WriteHook)WriteHook(edit,i,false);
#endif
            ++applied;Write(edit.root,edit.relative,edit.after);
#ifdef CURATOR_SETUP_TESTING
            if(WriteHook)WriteHook(edit,i,true);
#endif
        }
    }catch(...){
        bool restored=true;
        while(applied){const auto& edit=edits[--applied];try{const auto current=Read(edit.root,edit.relative);if(current==edit.before)continue;
            if(current!=edit.after){restored=false;continue;}Write(edit.root,edit.relative,edit.before);
        }catch(...){restored=false;}}
        if(!restored)throw std::runtime_error("setup rollback was incomplete; preserve the mod and restore affected files from this plugin's basefiles-and-backups/backups/madmike-town-vendor folder before retrying");
        throw;
    }
}
Result Ensure(const D2RL::PluginContext* context,std::string& error) noexcept {
    try {
        if(!context||context->loadScope!=D2RL::LoadScope::Mod)Data::Fail("automatic setup requires a mod-scoped installation");
        const auto location=Locate(*context);if(Complete(location.root))return Result::Ready;
        const InstallLock lock;if(Complete(location.root))return Result::Ready;
        const auto plan=Plan(location);Apply(location,plan);error.clear();
        context->LogInfo("The Curator: first-run setup completed with backups. Restart D2RLoader with this mod before playing. Later launches skip completed setup.");
        return Result::Installed;
    }catch(const std::exception& failure){error=std::string("The Curator setup stopped: ")+failure.what()+". The completion token is unset or unchanged; fix the reported input and restart D2RLoader to retry.";}
    catch(...){error="The Curator setup could not finish safely. Preserve the mod and check its setup backups before retrying.";}
    if(context)context->LogError(error.c_str());return Result::Failed;
}
