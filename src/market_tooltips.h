#pragma once
// Included inside MarketRuntime. Cache only immutable preview data and strings;
// no native item or widget pointer survives a callback.
MarketDisplay::SuperiorRanges superiorRanges;
MarketDisplay::SplashRanges splashRanges;
struct SuperiorCache {Items::ItemPreviewSpec spec{};std::vector<Items::ItemPreviewStat> stats;std::uint64_t game{},session{};std::string values,ranges;};
std::array<SuperiorCache,8> superiorCache;
std::array<SuperiorCache,8> splashCache;
std::array<SuperiorCache,8> damageCache;
std::string PreviewText(Items::ItemPreviewSpec spec,const std::vector<Items::ItemPreviewStat>& stats) {
    std::array<char,16384> text{};spec.statCount=static_cast<unsigned>(stats.size());spec.stats=stats.data();
    return items->getItemPreviewTooltip(owner,&spec,text.data(),static_cast<unsigned>(text.size()),nullptr)==Items::Result::Success?MarketDisplay::Tooltip(text.data()):"";
}
bool SameSuperior(const SuperiorCache& cache,const Row& row) {
    return cache.game==generation.load()&&cache.session==epoch.load()&&!cache.values.empty()
        &&std::memcmp(&cache.spec,&row.preview,sizeof(row.preview))==0&&cache.stats.size()==row.previewStats.size()
        &&(cache.stats.empty()||std::memcmp(cache.stats.data(),row.previewStats.data(),cache.stats.size()*sizeof(Items::ItemPreviewStat))==0);
}
std::string ExactDamageTooltip(const Row& row,std::string named,unsigned slot) {
    const auto definition=definitions.find(row.item.code);
    if(definition==definitions.end()||!definition->second.types.contains("weap")||!MarketDisplay::HasRangedDamageHeader(named))return named;
    auto& cache=damageCache[slot];if(SameSuperior(cache,row)&&cache.values==named)return cache.ranges;
    auto neutral=row.preview;neutral.flags=0;neutral.quality=Items::Quality::Normal;
    neutral.qualityRecordId=neutral.runewordRecordId=Items::RandomQualityRecord;
    std::fill(std::begin(neutral.prefixIds),std::end(neutral.prefixIds),0u);std::fill(std::begin(neutral.suffixIds),std::end(neutral.suffixIds),0u);
    const auto exact=PreviewText(neutral,row.previewStats);
    auto corrected=exact.empty()?named:MarketDisplay::ExactDamageHeader(named,exact);
    cache={};cache.spec=row.preview;cache.stats=row.previewStats;cache.game=generation.load();cache.session=epoch.load();cache.values=std::move(named);cache.ranges=corrected;return corrected;
}
std::string SuperiorTooltip(const Row& row,bool ranges,unsigned slot) {
    auto& cache=superiorCache[slot];auto normal=row.preview;normal.quality=Items::Quality::Normal;normal.flags=0;
    if(!SameSuperior(cache,row)){
        cache={};cache.spec=row.preview;cache.stats=row.previewStats;cache.game=generation.load();cache.session=epoch.load();
        auto header=row.preview;header.flags=0;const auto named=PreviewText(header,row.previewStats);cache.values=PreviewText(normal,row.previewStats);
        if(!named.empty()&&!cache.values.empty())cache.values=MarketDisplay::SuperiorValues(named,cache.values);
    }
    if(!ranges||cache.values.empty())return cache.values;
    if(!cache.ranges.empty())return cache.ranges;cache.ranges=cache.values;
    for(const auto& range:superiorRanges){auto low=row.previewStats,high=row.previewStats;bool present=false,valid=true;
        for(const auto& [id,shift]:range.stats)for(std::size_t i=0;i<low.size();++i)if(low[i].statId==id&&low[i].layer==0){
            const auto factor=1ll<<shift,lo=range.low*factor,hi=range.high*factor;
            if(lo<INT32_MIN||hi>INT32_MAX||low[i].value<lo||low[i].value>hi){valid=false;break;}
            low[i].value=static_cast<int>(lo);high[i].value=static_cast<int>(hi);present=true;
        }
        if(present&&valid){const auto lo=PreviewText(normal,low),hi=PreviewText(normal,high);if(!lo.empty()&&!hi.empty())cache.ranges=MarketDisplay::SuperiorSpan(std::move(cache.ranges),lo,hi);}
    }return cache.ranges;
}
std::string SplashTooltip(const Row& row,std::string ranged,unsigned slot) {
    if(!splashRanges.valid)return ranged;
    const auto bounds=splashRanges.Bounds(row.preview);if(!bounds.present||bounds.low==bounds.high)return ranged;
    const auto found=std::find_if(row.previewStats.begin(),row.previewStats.end(),[](const auto& stat){return stat.statId==splashRanges.stat&&stat.layer==0;});
    const auto factor=1ll<<splashRanges.shift;
    if(found==row.previewStats.end()||found->value<bounds.low*factor||found->value>bounds.high*factor)return ranged;
    auto& cache=splashCache[slot];if(SameSuperior(cache,row)&&cache.values==ranged)return cache.ranges;
    auto low=row.previewStats,high=row.previewStats;const auto index=static_cast<std::size_t>(found-row.previewStats.begin());
    low[index].value=static_cast<int>(bounds.low*factor);high[index].value=static_cast<int>(bounds.high*factor);auto spec=row.preview;spec.flags=0;
    const auto lo=PreviewText(spec,low),hi=PreviewText(spec,high);
    auto corrected=lo.empty()||hi.empty()?ranged:MarketDisplay::SuperiorSpan(ranged,lo,hi);
    cache={};cache.spec=row.preview;cache.stats=row.previewStats;cache.game=generation.load();cache.session=epoch.load();cache.values=std::move(ranged);cache.ranges=corrected;return corrected;
}
