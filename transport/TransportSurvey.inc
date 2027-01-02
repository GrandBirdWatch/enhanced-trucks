// Optional debug layer. Keep it out of the mission's offer list, GPS and objectives.
namespace surveyView {
constexpr unsigned deliveries = std::size(approaches), maxPins = 64;
constexpr unsigned yards = std::size(yardRadii)*yardDirections;
struct Spot {
    CargoBay bay{};
    unsigned shop{};
    char code[8]{};
    uiText::Id kind{};
    Hash key{};
};
struct Pin { int id{}; V pos{}; };
struct State {
    uint64_t format{}, when{};
    Pin pins[maxPins]{};
    bool hasLabel[maxPins]{};
};
extern "C" {
__declspec(dllexport) State et_vt_survey_v1{};
}
constexpr uint64_t signature = 0x4554565300010040ull;
static std::atomic<bool> enabled{};
static std::atomic<int> selected{};
static Spot spots[maxPins];
static unsigned total{};
static Pin pins[maxPins];
static char labels[maxPins][160];
static bool named[maxPins]{};
static DispatchLook look;
static Hash keyFor(const char *code) {
    Hash h{};
    for (const char *s : {"enhanced_trucks_vt_survey_",code})
        for (;*s;++s) {
            h += *s >= 'A' && *s <= 'Z' ? *s+32 : *s;
            h += h<<10;
            h ^= h>>6;
        }
    h += h<<3;
    h ^= h>>11;
    return h + (h<<15);
}
static void catalog() {
    if (total) return;
    const auto add = [](CargoBay bay, unsigned shop, char type, unsigned number, uiText::Id kind) {
        if (total >= maxPins) return;
        auto &spot = spots[total++];
        spot.bay = bay;
        spot.shop = shop;
        spot.kind = kind;
        snprintf(spot.code,sizeof spot.code,"%c%02u",type,number);
        spot.key = keyFor(spot.code);
    };
    for (unsigned i=0;i<deliveries;++i)
        add({approaches[i].pos,approaches[i].heading,delivery::halfWidth*2,delivery::halfLength*2},
            i,'D',i+1,uiText::Id::SurveyDrop);
    unsigned n=0;
    for (unsigned h=0;h<depotCount;++h)
        for (unsigned j=0;j<paintedCount(h);++j)
            if (!serviceAreaBlocked(parking[h][j].pos))
                add(parking[h][j],depots[h].origin,'P',++n,uiText::Id::SurveyPickup);
    for (unsigned j=0;j<yards;++j) {
        // Both orientations and both exits share the same centre.
        const unsigned index = (j/yardDirections)*2*yardDirections + j%yardDirections;
        add(yardSpace(meetingPoints[mudClub],index,false),depots[mudClub].origin,
            'Y',j+1,uiText::Id::SurveyYard);
    }
}
static bool wanted(unsigned i, int filter) { return !filter || int(i+1)==filter; }
static CargoBay position(unsigned i) {
    CargoBay bay = spots[i].bay;
    if (i < deliveries && route.variableStops && route.dropChecked && order.active() &&
        route.drop.label == deliveryShop(i).label) {
        bay.pos = route.drop.pos;
        bay.heading = route.drop.heading;
    }
    return bay;
}
static void save(uint64_t now) {
    auto &out = et_vt_survey_v1;
    out.format = signature;
    out.when = now;
    memcpy(out.pins,pins,sizeof pins);
    memcpy(out.hasLabel,named,sizeof named);
}
static void adopt(const State &old, uint64_t now) {
    if (old.format != signature || !old.when || now < old.when || now-old.when > 30000) return;
    for (unsigned i=0;i<total;++i) {
        const auto &p=old.pins[i];
#ifdef VISE_GAMEUI_API_VERSION
        if (old.hasLabel[i]) {
            look.prepare(false);
            named[i]=look.api.version==VISE_GAMEUI_API_VERSION &&
                     look.api.size>=offsetof(vise_gameui_api_v1,text_clear)+sizeof look.api.text_clear &&
                     look.api.text_clear;
        }
#endif
        if (p.id && !pins[i].id && sameTarget(p.id,p.pos)) pins[i]=p;
    }
}
static void install() {
    catalog();
    static bool started{};
    if (started) return;
    started = true;
    // A developer can request a preview on this PID's next targeted load.
    // Do not persist it to the player's settings or reserve an input binding.
    wchar_t name[96]{};
    swprintf(name,std::size(name),L"Local\\EnhancedTrucks.VT.Survey.%lu",GetCurrentProcessId());
    if (HANDLE event=OpenEventW(SYNCHRONIZE,FALSE,name)) {
        enabled = WaitForSingleObject(event,0)==WAIT_OBJECT_0;
        CloseHandle(event);
    }
}

static bool clear(unsigned i) {
    auto &p=pins[i];
    if (p.id) {
        int id=p.id;
        game::invoke<void>(native::MAP::REMOVE_BLIP,&id);
        if (sameTarget(p.id,p.pos)) return false;
        if (id) {
            TransportMarker old{};
            old.id=id;
            if (!old.gone()) return false;
        }
        p={};
    }
#ifdef VISE_GAMEUI_API_VERSION
    if (named[i] && look.api.text_clear(look.api.ctx,spots[i].key)!=VISE_OK) return false;
#endif
    named[i]=false;
    return true;
}
static bool name(unsigned i) {
    auto &s=spots[i];
    snprintf(labels[i],sizeof labels[i],"%s  %s · %s",s.code,uiText::get(s.kind),deliveryShop(s.shop).displayName());
#ifdef VISE_GAMEUI_API_VERSION
    auto &api=look.api;
    if (api.version == VISE_GAMEUI_API_VERSION && api.size>=offsetof(vise_gameui_api_v1,text_clear)+sizeof api.text_clear &&
        api.text_set && api.text_clear && api.text_set(api.ctx,s.key,labels[i])==VISE_OK)
        return named[i]=true;
#endif
    return false;
}
static bool sync(bool active) {
    static bool checked{}, dirty{};
    if (!checked) {
        checked=true;
        catalog();
        State old{};
        if (deckReload::readExport("et_vt_survey_v1",old)) {
            adopt(old,GetTickCount64());
            dirty=true;
        }
    }
    const bool show = active && enabled.load();
    if (!show && !dirty) return true;
    const int filter=selected.load();
    static uiText::Locale language=uiText::Locale::Count;
    static int last=-1;
    static unsigned poll{};
    static bool translated[maxPins]{};
    if (language!=uiText::current()) {
        language=uiText::current();
        for (auto &ok:translated) ok=false;
    }
    if (show) look.prepare(false);
    unsigned remaining=0, live=0, budget=10;
    for (unsigned j=0;j<total;++j) {
        const unsigned i=(j+10*poll)%total;
        auto &p=pins[i];
        const auto bay=position(i);
        const bool want=show && wanted(i,filter);
        if (!want || (p.id && (distance(p.pos,bay.pos)>.1f || fabsf(p.pos.z-bay.pos.z)>.1f))) {
            if (!clear(i)) { ++remaining; continue; }
            translated[i]=false;
        }
        if (!want) continue;
        if (p.id && i%24 == poll%24) {
            TransportMarker probe{};
            probe.id=p.id;
            if (probe.gone()) p={};
        }
        if ((!named[i] || !translated[i] || !p.id) && budget) {
            --budget;
            if (!named[i] || !translated[i]) translated[i]=name(i);
            if (!p.id && named[i]) {
                const bool pickup=i>=deliveries;
                const int id=game::invoke<int>(native::MAP::BLIP_ADD_FOR_COORDS,
                                               pickup ? contactStyle : objectiveStyle,bay.pos);
                if (id>0) {
                    p={id,bay.pos};
                    if (pickup) game::invoke<void>(native::MAP::SET_BLIP_SPRITE,id,transport::cargoSprite,false);
                    game::invoke<void>(native::MAP::_BLIP_SET_TEXT_BY_HASH,id,spots[i].key);
                }
            }
        }
        live+=p.id!=0;
    }
    ++poll;
    dirty=show || remaining;
    if (!dirty) look.release();
    if (!remaining && live==(show ? (filter ? 1u : total) : 0u)) {
        const int mode=show ? filter : -1;
        if (last!=mode) {
            char line[128];
            snprintf(line,sizeof line,"Transport: survey %s markers=%u.",!show ? "off" :
                     filter ? spots[filter-1].code : "all",live);
            logLine(line);
            last=mode;
        }
    } else last=-2;
    return !dirty;
}

// The inspector deliberately shows a configured site even if it fails a
// mission clearance probe. Y marks a centre only, not a promised parking pose.
struct Outline {
    delivery::Point corner[4]{}, label{};
    float r{},g{},b{};
    char code[8]{};
};
struct Batch {
    Outline items[yards+2]{};
    unsigned size{};
    uint64_t time{};
};
static Batch published;
static std::atomic<bool> submitted{};
static delivery::Point screen(V pos) {
    delivery::Point p{};
    p.visible=game::invoke<BOOL>(native::GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD,pos,&p.x,&p.y)
              && std::isfinite(p.x) && std::isfinite(p.y);
    return p;
}
static void project(bool active) {
    static bool visible{}, logged{};
    if (!delivery::registered) return;
    const bool show=active && enabled.load() && gameInView() && !CAM::IS_SCREEN_FADED_OUT() &&
                    !CAM::IS_SCREEN_FADING_OUT() && game::invoke<BOOL>(native::CAMERA::IS_GAMEPLAY_CAM_RENDERING);
    if (!show && !visible) return;
    Batch batch{};
    if (show) {
        const V camera=game::invoke<V>(native::CAMERA::GET_FINAL_RENDERED_CAM_COORD);
        const int filter=selected.load();
        static delivery::Surface planes[maxPins]{};
        static V sampled[maxPins]{};
        static uint64_t refresh[maxPins]{};
        batch.time=GetTickCount64();
        bool sampledThisFrame=false;
        for (unsigned i=0;i<total && batch.size<std::size(batch.items);++i) {
            if (!wanted(i,filter)) continue;
            auto bay=position(i);
            if (!finite(camera) || distance(camera,bay.pos)>75.f || fabsf(camera.z-bay.pos.z)>45.f) continue;
            const bool drop=i<deliveries, yard=spots[i].code[0]=='Y';
            const Site site{bay.pos,bay.heading};
            const float x=yard ? .55f : bay.width*.5f, y=yard ? .55f : bay.length*.5f;
            auto &floor=planes[i];
            if (!refresh[i] || distance(sampled[i],site.pos)>.1f) {
                sampled[i]=site.pos;
                floor={site.pos.z};
                refresh[i]=1;
            }
            if (!sampledThisFrame && batch.time>=refresh[i]) {
                sampledThisFrame=true;
                refresh[i]=batch.time+2500;
                const float z=ground(site.pos), right=ground(delivery::offset(site,x,0)),
                            front=ground(delivery::offset(site,0,y));
                if (fabsf(z-site.pos.z)<1.65f && fabsf(right-z)<x*.15f && fabsf(front-z)<y*.15f)
                    floor={z,(right-z)/x,(front-z)/y};
            }
            auto &line=batch.items[batch.size++];
            memcpy(line.code,spots[i].code,sizeof line.code);
            line.r=drop || yard ? 1.f : .24f;
            line.g=drop ? 116/255.f : .85f;
            line.b=drop ? 166/255.f : yard ? .24f : 1.f;
            for (int j=0;j<4;++j) {
                V p=floor.at(site,(j==0 || j==3) ? -x : x,j<2 ? -y : y);
                p.z+=.085f;
                line.corner[j]=screen(p);
            }
            // D03 and one painted Vice stall share a centre.
            V label=floor.at(site,0,drop ? 1.2f : yard ? 0.f : -1.2f);
            label.z+=drop ? 1.45f : .75f;
            line.label=screen(label);
        }
    }
    AcquireSRWLockExclusive(&delivery::frameLock);
    published=batch;
    ReleaseSRWLockExclusive(&delivery::frameLock);
    visible=show;
    if (!show) { logged=false; submitted=false; }
    else if (!logged && submitted.load()) {
        logged=true;
        logLine("Transport: survey outlines submitted to HUD.");
    }
}
} // namespace surveyView

static void delivery::drawSurvey(const vise_draw_api_v1 *api) {
    using namespace surveyView;
    if (!surveyView::enabled.load() || !TryAcquireSRWLockShared(&frameLock)) return;
    const auto batch=surveyView::published;
    ReleaseSRWLockShared(&frameLock);
    if (!batch.time || GetTickCount64()-batch.time>150) return;
    const float w=api->viewport_width, h=api->viewport_height, scale=std::max(.85f,h/1080.f);
    for (unsigned i=0;i<batch.size;++i) {
        const auto &s=batch.items[i];
        for (int j=0;j<4;++j) {
            const auto &a=s.corner[j], &b=s.corner[(j+1)%4];
            if (!a.visible || !b.visible) continue;
            api->draw_line(api->ctx,a.x*w,a.y*h,b.x*w,b.y*h,s.r,s.g,s.b,.94f,2.5f*scale);
            submitted.store(true,std::memory_order_relaxed);
        }
        if (s.label.visible && api->draw_text) {
            const float x=s.label.x*w, y=s.label.y*h;
            if (api->draw_rect) api->draw_rect(api->ctx,x-24*scale,y-2*scale,48*scale,24*scale,0,0,0,.82f,4*scale);
            api->draw_text(api->ctx,x,y,{s.code,strlen(s.code)},scale,s.r,s.g,s.b,1.f,VISE_TEXT_ALIGN_CENTER);
        }
    }
}
bool surveyEnabled() { return surveyView::enabled.load(); }
void enableSurvey(bool on) { surveyView::enabled=on; }
int surveyIndex() { return surveyView::selected.load(); }
void selectSurvey(int index) {
    if (index>=0 && unsigned(index)<=surveyView::total) surveyView::selected=index;
}
unsigned surveyOptions(const char **options,unsigned capacity) {
    using namespace surveyView;
    catalog();
    if (!options || capacity<=total) return 0;
    options[0]=uiText::get(uiText::Id::SurveyAll);
    static char titles[maxPins][128];
    for (unsigned i=0;i<total;++i) {
        snprintf(titles[i],sizeof titles[i],"%s  %s",spots[i].code,deliveryShop(spots[i].shop).displayName());
        options[i+1]=titles[i];
    }
    return total+1;
}
