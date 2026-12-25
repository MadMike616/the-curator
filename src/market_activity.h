#pragma once
// Included inside Market after State/FindEntry. No native item mutation here.
inline void RecordTrade(State& s,std::uint64_t origin,std::string_view event,std::string_view who,std::string_view name,
                        std::string_view condition,std::uint32_t code,unsigned quality,unsigned quantity,
                        const std::vector<Payment>& payment,std::int64_t at) {
    if(who.empty()||std::any_of(s.history.begin(),s.history.end(),[&](const auto& h){return h.origin==origin&&h.event==event&&h.owner==who;}))return;
    s.nextId=std::max(s.nextId,origin+1);
    s.history.push_back({s.nextId++,origin,at,std::string(who),std::string(name),std::string(condition),std::string(event),code,quality,quantity,payment});
    if(s.history.size()>200)s.history.erase(s.history.begin(),s.history.begin()+(s.history.size()-200));
}
inline void RecordListing(State& s,const Listing& l,std::string_view event,std::int64_t at) {
    if(event=="Collected")event="Sold";
    if(event=="Sold"&&(!l.player||l.status!="claimed"))return;
    RecordTrade(s,l.id,event,l.owner,l.name,l.condition,l.item.code,l.item.quality,l.bundleCount,event=="Returned"?std::vector<Payment>{}:l.payment,at);
    for(auto& h:s.history)if(h.origin==l.id&&h.owner==l.owner&&h.event==event){
        if(!l.historyIcon.empty())h.icon=l.historyIcon;if(l.historyColor)h.color=l.historyColor;if(l.historyGraphic>=0)h.graphic=l.historyGraphic;break;}
}
inline void NormalizeHistory(State& s) {
    if(s.historyPolicy>=1)return;
    std::vector<TradeRecord> completed;
    for(auto h:s.history){
        if(h.event=="Sold"){
            if(std::any_of(s.history.begin(),s.history.end(),[&](const auto& other){return other.origin==h.origin&&other.owner==h.owner&&other.event=="Collected";}))continue;
            if(std::none_of(s.listings.begin(),s.listings.end(),[&](const auto& l){return l.id==h.origin&&l.owner==h.owner&&l.player&&l.status=="claimed";}))continue;
        }
        if(h.event=="Collected"){
            for(const auto& prior:s.history)if(prior.origin==h.origin&&prior.owner==h.owner&&prior.event=="Sold"){
                if(h.icon.empty())h.icon=prior.icon;if(!h.color)h.color=prior.color;if(h.graphic<0)h.graphic=prior.graphic;break;}
            h.event="Sold";
        }
        auto prior=std::find_if(completed.begin(),completed.end(),[&](const auto& other){return h.event=="Sold"&&other.event==h.event&&other.origin==h.origin&&other.owner==h.owner;});
        if(prior==completed.end())completed.push_back(std::move(h));else if(h.at>=prior->at)*prior=std::move(h);
    }
    s.history=std::move(completed);s.historyPolicy=1;
}
// Only retain unresolved journals from testing.5; requests are no longer offered.
inline void RetireRequests(State& s) {
    std::erase_if(s.requests,[](const auto& r){return r.status!="fulfilling";});
}
inline void WritePayments(std::ostream& out,const char* key,const std::vector<Payment>& payment) {
    out<<key<<" = [";bool first=true;for(const auto& p:payment){if(!first)out<<',';first=false;out<<'['<<p.code<<','<<p.quantity<<']';}out<<"]\n";
}
inline void WriteFingerprint(std::ostream& out,const Fingerprint& f) {out<<'['<<f.code<<','<<f.quality<<','<<f.generation<<','<<f.seed<<','<<f.record<<','<<f.quantity<<']';}
inline bool HistoryIcon(std::string_view icon) {
    return icon.empty()||(icon.size()<=256&&icon.starts_with("ITEMS/")&&icon.find("//")==std::string_view::npos
        &&std::all_of(icon.begin(),icon.end(),[](unsigned char ch){return (ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||(ch>='0'&&ch<='9')||ch=='/'||ch=='_'||ch=='-';}));
}
inline void ReadArtwork(const toml::table& row,std::string& icon,char& color,int& graphic,const char* iconKey="icon",const char* colorKey="color",const char* graphicKey="graphic") {
    icon=String(row,iconKey);const auto value=String(row,colorKey);const auto index=Integer(row,graphicKey,-1);
    if(!HistoryIcon(icon)||(row.contains(iconKey)&&!row[iconKey].is_string())||(row.contains(colorKey)&&(!row[colorKey].is_string()||value.size()!=1||std::string_view("01234589").find(value[0])==std::string_view::npos))
        ||(row.contains(graphicKey)&&!row[graphicKey].is_integer())||index < -1||index>5)throw std::runtime_error("Invalid Market history artwork.");
    color=value.empty()?'\0':value[0];graphic=static_cast<int>(index);
}
inline void SerializeActivity(std::ostream& out,const State& s) {
    for(const auto& w:s.watches){out<<"\n[[watches]]\nid = "<<w.id<<"\nowner = "<<Quote(w.owner)<<"\nquery = "<<Quote(w.query)<<"\nquality = "<<w.quality<<'\n';
        for(const auto* key:{"seen","pending"}){out<<key<<" = [";bool first=true;for(auto id:std::string_view(key)=="seen"?w.seen:w.pending){if(!first)out<<',';first=false;out<<id;}out<<"]\n";}}
    for(const auto& h:s.history){out<<"\n[[history]]\nid = "<<h.id<<"\norigin = "<<h.origin<<"\nat = "<<h.at<<"\nowner = "<<Quote(h.owner)<<"\nname = "<<Quote(h.name)
        <<"\ncondition = "<<Quote(h.condition)<<"\nevent = "<<Quote(h.event)<<"\ncode = "<<h.code<<"\nquality = "<<h.quality<<"\nquantity = "<<h.quantity<<'\n';WritePayments(out,"payment",h.payment);
        if(!h.icon.empty())out<<"icon = "<<Quote(h.icon)<<'\n';if(h.color)out<<"color = "<<Quote(std::string(1,h.color))<<'\n';if(h.graphic>=0)out<<"graphic = "<<h.graphic<<'\n';}
    for(const auto& r:s.requests){out<<"\n[[requests]]\nid = "<<r.id<<"\nentry = "<<Quote(r.entry)<<"\nname = "<<Quote(r.name)<<"\ncondition = "<<Quote(r.condition)<<"\nstatus = "<<Quote(r.status)
        <<"\nowner = "<<Quote(r.owner)<<"\nquantity = "<<r.quantity<<"\ncreated = "<<r.created<<"\nexpires = "<<r.expires<<"\ncompleted = "<<r.completed<<'\n';WritePayments(out,"reward",r.reward);
        out<<"inputs = [";bool first=true;for(const auto& input:r.inputs){if(!first)out<<',';first=false;out<<'[';WriteFingerprint(out,input.item);out<<','<<input.take<<']';}out<<"]\noutputs = [";
        first=true;for(const auto& output:r.outputs){if(!first)out<<',';first=false;WriteFingerprint(out,output);}out<<"]\n";}
}
inline Fingerprint ReadFingerprint(const toml::node& node) {
    const auto* a=node.as_array();if(!a||a->size()!=6)throw std::runtime_error("Invalid Market activity item identity.");std::array<std::int64_t,6> v{};
    for(unsigned j=0;j<6;++j){const auto n=(*a)[j].value<std::int64_t>();if(!(*a)[j].is_integer()||!n||*n<(j==4?-1:0)||*n>(j==4?INT32_MAX:static_cast<std::int64_t>(UINT32_MAX)))throw std::runtime_error("Invalid Market activity item identity.");v[j]=*n;}
    if(!v[0]||v[1]<1||v[1]>8||!v[5])throw std::runtime_error("Invalid Market activity item identity.");
    return {static_cast<unsigned>(v[0]),static_cast<unsigned>(v[1]),static_cast<unsigned>(v[2]),static_cast<unsigned>(v[3]),static_cast<int>(v[4]),static_cast<unsigned>(v[5])};
}
inline std::vector<Payment> ReadPayments(const toml::table& row,const char* key,const Catalog& c) {
    std::vector<Payment> result;unsigned total=0;std::set<std::uint32_t> seen;
    for(const auto& p:Array(row,key,3)){const auto* a=p.as_array();if(!a||a->size()!=2||!(*a)[0].is_integer()||!(*a)[1].is_integer())throw std::runtime_error("Invalid Market activity payment.");
        Payment v{(*a)[0].value_or(0u),(*a)[1].value_or(0u)};if(!FindCurrency(c,v.code)||!v.quantity||v.quantity>60||!seen.insert(v.code).second)throw std::runtime_error("Invalid Market activity payment.");total+=v.quantity;result.push_back(v);}
    if(total>60)throw std::runtime_error("Market activity payment exceeds its limit.");return result;
}
inline void ParseActivity(const toml::table& doc,State& s,const Catalog& c) {
    std::set<std::uint64_t> ids;for(const auto& l:s.listings)ids.insert(l.id);
    const auto identity=[&](const toml::table& row){const auto n=Integer(row,"id");if(n<=0||static_cast<std::uint64_t>(n)>=s.nextId||!ids.insert(static_cast<std::uint64_t>(n)).second)throw std::runtime_error("Invalid Market activity sequence.");return static_cast<std::uint64_t>(n);};
    const auto validateOwner=[](const std::string& value){if(value.empty()||value.size()>64||std::any_of(value.begin(),value.end(),[](char x){return static_cast<unsigned char>(x)<32;}))throw std::runtime_error("Invalid Market activity owner.");};
    std::map<std::string,unsigned> watchCounts;
    if(doc["watches"])for(const auto& n:Array(doc,"watches",128)){const auto* t=n.as_table();if(!t)throw std::runtime_error("Invalid saved search.");SavedSearch w;w.id=identity(*t);w.owner=String(*t,"owner");validateOwner(w.owner);w.query=String(*t,"query");w.quality=Bounded(*t,"quality",0,0,11);
        if(++watchCounts[w.owner]>12)throw std::runtime_error("Too many saved searches for one character.");
        if(w.query.size()>256||(w.query.empty()&&!w.quality)||std::any_of(w.query.begin(),w.query.end(),[](char x){return static_cast<unsigned char>(x)<32;}))throw std::runtime_error("Invalid saved search.");
        std::set<std::uint64_t> notices;for(const auto* key:{"seen","pending"})for(const auto& v:Array(*t,key,1024)){const auto id=v.value<std::int64_t>();if(!v.is_integer()||!id||*id<=0||static_cast<std::uint64_t>(*id)>=s.nextId||!notices.insert(static_cast<std::uint64_t>(*id)).second)throw std::runtime_error("Invalid watch receipt.");
            (std::string_view(key)=="seen"?w.seen:w.pending).push_back(static_cast<std::uint64_t>(*id));}s.watches.push_back(std::move(w));}
    if(doc["history"])for(const auto& n:Array(doc,"history",200)){const auto* t=n.as_table();if(!t)throw std::runtime_error("Invalid trade history.");TradeRecord h;h.id=identity(*t);const auto origin=Integer(*t,"origin");if(origin<=0||static_cast<std::uint64_t>(origin)>=s.nextId)throw std::runtime_error("Invalid trade history origin.");h.origin=static_cast<std::uint64_t>(origin);
        h.owner=String(*t,"owner");validateOwner(h.owner);h.at=Integer(*t,"at");h.name=String(*t,"name");h.condition=String(*t,"condition");h.event=String(*t,"event");h.code=Bounded(*t,"code",0,1,UINT32_MAX);h.quality=Bounded(*t,"quality",2,1,8);h.quantity=Bounded(*t,"quantity",1,1,40);
        if(h.at<0||h.name.empty()||h.name.size()>512||h.condition.size()>512||!std::set<std::string>{"Bought","Sold","Collected","Returned","Fulfilled"}.contains(h.event))throw std::runtime_error("Invalid trade history.");h.payment=ReadPayments(*t,"payment",c);
        ReadArtwork(*t,h.icon,h.color,h.graphic);s.history.push_back(std::move(h));}
    if(doc["requests"])for(const auto& n:Array(doc,"requests",20)){const auto* t=n.as_table();if(!t)throw std::runtime_error("Invalid buying request.");BuyingRequest r;r.id=identity(*t);r.entry=String(*t,"entry");r.name=String(*t,"name");r.condition=String(*t,"condition");r.status=String(*t,"status");r.owner=String(*t,"owner");r.quantity=Bounded(*t,"quantity",1,1,40);
        r.created=Integer(*t,"created");r.expires=Integer(*t,"expires");r.completed=Integer(*t,"completed");const auto* e=FindEntry(c,r.entry);
        if(!e||e->bundleOnly||e->quality!=2||(e->kind!="base"&&e->kind!="material"&&e->kind!="rune")||r.name.empty()||r.name.size()>512||r.condition.size()>512||r.created<0||r.expires<r.created||r.completed<0
            ||!std::set<std::string>{"open","fulfilling","completed","expired"}.contains(r.status)||(e->kind=="base"&&r.quantity!=1))throw std::runtime_error("Invalid buying request.");
        if(!r.owner.empty())validateOwner(r.owner);if(r.status=="fulfilling"&&r.owner.empty())throw std::runtime_error("Unowned pending buying request.");r.reward=ReadPayments(*t,"reward",c);if(r.reward.empty())throw std::runtime_error("Empty buying-request reward.");
        unsigned taken=0;for(const auto& value:Array(*t,"inputs",40)){const auto* a=value.as_array();if(!a||a->size()!=2||!(*a)[1].is_integer())throw std::runtime_error("Invalid buying-request input.");RequestInput input{ReadFingerprint((*a)[0]),(*a)[1].value_or(0u)};if(!input.take||input.take>input.item.quantity||input.take>40||input.item.code!=e->code||input.item.quality!=2||input.item.record!=-1)throw std::runtime_error("Invalid buying-request input.");taken+=input.take;r.inputs.push_back(input);}
        for(const auto& value:Array(*t,"outputs",60)){auto f=ReadFingerprint(value);if(!FindCurrency(c,f.code)||f.quality!=2||f.quantity!=1||f.record!=-1)throw std::runtime_error("Invalid buying-request reward identity.");r.outputs.push_back(f);}
        if(r.inputs.size()+r.outputs.size()>64)throw std::runtime_error("Buying request exceeds transaction limit.");
        if(r.status=="open"&&(!r.owner.empty()||!r.inputs.empty()||!r.outputs.empty()))throw std::runtime_error("Open buying request contains a transaction journal.");
        if(r.status=="fulfilling"||r.status=="completed"){
            unsigned count=0;std::map<std::uint32_t,unsigned> promised,actual;for(const auto& p:r.reward){count+=p.quantity;promised[p.code]+=p.quantity;}for(const auto& f:r.outputs)++actual[f.code];
            if(taken!=r.quantity||r.outputs.size()!=count||promised!=actual)throw std::runtime_error("Buying-request journal does not match its contract.");}
        s.requests.push_back(std::move(r));}
}
