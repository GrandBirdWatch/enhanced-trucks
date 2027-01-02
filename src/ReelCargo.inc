// 1.0.2.1 trailers / veh_ps_trailers_amb_ext_cargo09.
// Match the five reels and the six pairs of ratchets by their local positions.
// Prop-set enumeration order is not a persistent object ID.
namespace reelCargo {
namespace props = vise::natives::PROPSET;
namespace ent = vise::natives::ENTITY;
namespace action = vise::natives::PLAYER;
constexpr uint64_t Trailer = 0xfe29572e616c25adull, Ratchet = 0x9f5d9b9259072d06ull;
constexpr uint64_t Small = 0xaf2280a6021cc339ull, Large = 0x375e713e02c582b1ull;
struct Place { uint64_t key; V center; };
constexpr Place positions[] = {
    {Small,{0,-5.330f,1.393f}}, {Small,{0,-3.193f,1.393f}}, {Small,{.309f,-1.247f,1.392f}},
    {Large,{.008f,1.354f,1.794f}}, {Large,{0,4.372f,1.794f}}
};
struct Belt { float y; int reel; };
constexpr Belt belts[] = {{-5.310f,0},{-2.951f,1},{-1.342f,2},{.771f,3},{1.721f,3},{4.867f,4}};
static V pin(int i) { return {i < 6 ? -1.577f : 1.577f, belts[i%6].y, .130f}; }
static float distance(V a,V b) {
    return hypotf(hypotf(a.x-b.x,a.y-b.y),a.z-b.z);
}
static int closest(V p) {
    if (!(fabsf(p.x)>1.27f && fabsf(p.x)<2.95f && fabsf(p.z)<1.9f)) return -1;
    float best=.93f;
    int choice=-1;
    for (int i=p.x<0 ? 0 : 6, end=i+6; i<end; ++i) {
        const float d=fabsf(p.y-pin(i).y);
        if (d<best) { choice=i; best=d; }
    }
    return choice;
}
// The trailer's prop set owns the straps. The entity and world rope natives
// look up different owners. Use the same per-rope switch and streaming logic
// as the game, leaving the prop set, its placement IDs and other belts intact.
constexpr uint32_t strapKeys[] = {0xc957f625,0xa417aba5,0x5bd79b2a,0x665eb038,0x70a244bf};
enum class Status { Unknown, Absent, Loading, Present, Disabled };
struct Strap {
    Status status=Status::Unknown;
    unsigned char mode{};
    bool secure() const { return status==Status::Present && mode!=1; }
    bool busy() const { return status==Status::Unknown || status==Status::Loading; }
};
// _ADD_PROP_SET_FOR_VEHICLE leaves +9C (the optional population tag)
// zero even when slot 1, the vehicle owner and the rope manager are valid.
template<class Read32>
static unsigned ownedCount(uint32_t vehicle,Read32 read) {
    if (vehicle==~0u || read(0x94u)!=vehicle) return 0;
    auto n=read(0x2cu);
    return n<=256 ? n : 0;
}
#ifndef MULE_TEST
using Ptr=unsigned char *;
template<class T> static T field(const unsigned char *base,unsigned off,T fallback={}) {
    T value{};
    return base && PoseView::read(base+off,value) ? value : fallback;
}
struct NativeSet {
    Ptr image{}, set{}, manager{};
    unsigned count{};
    bool bind(Entity trailer,Entity group) {
        size_t size{};
        image=static_cast<Ptr>(getGameImage(&size));
        if (!image || size<0xabcc520 || getGameVersion()!=1794606036u ||
            memcmp(image+0x29ea680,"\x56\x48\x83\xec\x20\xe8\x46\xcc\xa4\xfd",10) ||
            memcmp(image+0xd35050,"\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff",10) ||
            memcmp(image+0xaea10,"\x44\x39\xc1\x76\x4e\x44\x89\xc0\x8b\x04\x82\x48",12) ||
            memcmp(image+0x2a6520,"\x41\x56\x56\x57\x53\x48\x83\xec\x38",9) ||
            memcmp(image+0x2e7cd60,"\x56\x48\x83\xec\x20\x48\x89\xce\xe8\x83\xfe\xff\xff",13) ||
            memcmp(image+0x2e7c050,"\x8a\x41\x2c\x45\x00\xc0\x41\x08\xd0\x24\xfc\x41\x08\xc0\x44\x88\x41\x2c\xc3",19))
            return false;
        using Resolve=Ptr(*)(const Entity*);
        alignas(16) Entity g=group,v=trailer;
        set=reinterpret_cast<Resolve>(image+0x29ea680)(&g);
        auto vehicle=reinterpret_cast<Resolve>(image+0xd35050)(&v);
        if (!set || !vehicle) return false;
        count=ownedCount(field<uint32_t>(vehicle,0x9c,~0u),
                         [&](unsigned off){ return field<uint32_t>(set,off,~0u); });
        if (!count) return false;
        manager=field<Ptr>(set,0x110);
        return manager && field<unsigned>(manager,0x18)==2 &&
            field<uint32_t>(manager,0x14)==field<uint32_t>(set,0x58,~0u) &&
            field<uint32_t>(manager,0x1c)==field<uint32_t>(set,0x5c,~0u);
    }
    Entity member(unsigned i,uint64_t *placement=nullptr) const {
        // Same generation-checked lookup used by the rope attachment resolver.
        // Do not enumerate with the take-ownership argument of GET_ENTITIES_FROM_PROP_SET.
        auto list=field<Ptr>(set,0x30);
        if (!list || i>=count || field<unsigned>(set,0x2c)!=count) return {};
        auto obj=reinterpret_cast<Ptr(*)(unsigned,Ptr,unsigned)>(image+0xaea10)(count,list,i);
        if (placement) *placement=field<uint64_t>(obj,0xa8);
        alignas(16) Entity result{};
        if (obj) reinterpret_cast<void(*)(Ptr,Entity*,int)>(image+0x2a6520)(obj,&result,2);
        return result;
    }
    Strap inspect(int bay,int change=-1) const {
        if (bay<0 || bay>=5) return {};
        if (count!=17) return {};
        return inspectKey(0x62729c75,strapKeys[bay],10,change);
    }
    Strap inspectKey(uint32_t layout,uint32_t key,unsigned n,int change=-1) const {
        auto record=reinterpret_cast<Ptr(*)(Ptr,uint32_t,uint32_t)>(image+0x2e7cd60)(manager,key,key);
        auto def=field<Ptr>(record,0x20);
        if (!record || field<Ptr>(record,0)!=image+0x638d7b0 ||
            field<uint64_t>(record,0x10)!=field<uint64_t>(manager,0x10,~0ull) ||
            field<uint64_t>(record,0x18)!=field<uint64_t>(manager,0x18,~0ull) ||
            field<uint32_t>(def,0)!=key || field<unsigned>(def,0x10)!=2 ||
            field<uint32_t>(def,0x14)!=layout || field<unsigned>(def,0x14c)!=n ||
            field<uint32_t>(def,0xd8)!=0x91b54a4b) return {};
        auto mode=field<unsigned char>(record,0x2c,0xff);
        if (change>=0) {
            // bit 0 selects the override, bit 1 enables this exact native strap.
            reinterpret_cast<void(*)(Ptr,bool,bool)>(image+0x2e7c050)(record,change&1,change&2);
            mode=field<unsigned char>(record,0x2c,0xff);
            if ((mode&3)!=change) return {};
        }
        mode&=3;
        auto rope=field<Ptr>(record,8);
        if (field<int>(record,0x28)!=-1) return {Status::Loading,mode};
        if (!rope) return {mode==1?Status::Disabled:Status::Absent,mode};
        if (field<Ptr>(rope,0)!=image+0x638d570 || field<Ptr>(rope,0x220)!=record ||
            field<unsigned>(rope,0x44)!=n || !field<Ptr>(rope,0x48)) return {Status::Loading,mode};
        return {Status::Present,mode};
    }
};
#endif
#ifdef MULE_TEST
static Strap (*mockStrap)(Entity,Entity,int,int);
#endif
static Strap strap(Entity trailer,Entity group,int bay,int change=-1) {
#ifdef MULE_TEST
    return mockStrap ? mockStrap(trailer,group,bay,change) : Strap{};
#else
    NativeSet data;
    if (!data.bind(trailer,group)) return {};
    return data.inspect(bay,change);
#endif
}
struct Rack {
    Entity trailer{}, group{}, buckles[12]{}, reels[5]{};
    bool map(Entity h,uint64_t key,V local) {
        if (!h.valid()) return false;
        if (key==Ratchet) {
            int i=closest(local);
            if (i<0 || buckles[i].valid() || !(distance(pin(i),local)<.14f)) return false;
            buckles[i]=h;
            return true;
        }
        for (int i=0;i<5;++i)
            if (key==positions[i].key && distance(positions[i].center,local)<.50f) {
                if (reels[i].valid()) return false;
                reels[i]=h;
                return true;
            }
        return false;
    }
    bool current() const {
        return same(trailer,Trailer) && group.valid() &&
            game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,trailer,1)==group;
    }
#ifndef MULE_TEST
    bool read(Entity vehicle, Entity set) {
        *this={};
        trailer=vehicle;
        group=set;
        NativeSet data;
        if (!data.bind(vehicle,set)) return false;
        for (int i=0;i<5;++i)
            if (data.inspect(i).status==Status::Unknown) return false;
        bool ok=true;
        int loose=0;
        for (int i=0;ok && i<17;++i) {
            Entity h=data.member(i);
            if (!alive(h)) { ok=false; break; }
            const auto key=model(h);
            const Entity parent=GET_ENTITY_ATTACHED_TO(h);
            if (parent==vehicle) ok=map(h,key,relative(vehicle,h));
            else if ((key==Small || key==Large) && !parent.valid()) {
                // A released reel may already be on the ground. Only a
                // stationary reel back in its original bay can be secured.
                ++loose;
                if (parked(h)) map(h,key,relative(vehicle,h));
            } else ok=false;
        }

        for (Entity h:buckles) if (!h.valid()) ok=false;
        if (!ok || !current()) return false;
        unsigned present=0;
        if (!data.bind(vehicle,set)) return false;
        for (int i=0;i<5;++i) {
            auto state=data.inspect(i);
            if (state.status==Status::Unknown) return false;
            present+=state.secure();
        }
        char line[160];
        snprintf(line,sizeof line,"Cable reels: bound 12 ratchets, 5 reels (%d loose), straps=%u/5, group %llx.",loose,present,
                 (unsigned long long)group.b);
        logLine(line);
        return true;
    }
#endif
};
struct Target {
    Entity trailer{}, group{}, buckle{}, reel{};
    int index=-1;
    bool release{};
    uint32_t key{}; // nonzero for a data-driven strap
    V anchor{};
    bool operator==(const Target &t) const {
        return trailer==t.trailer && group==t.group && buckle==t.buckle && reel==t.reel &&
            index==t.index && release==t.release && key==t.key;
    }
    int bay() const { return belts[index%6].reel; }
};
static Target choose(Target t, bool mounted, Strap belt) {
    if (belt.busy()) return {};
    t.release=mounted && belt.secure();
    return t;
}
static Target select(const Rack &rack, V player) {
    const int i=closest(player);
    if (i<0 || !rack.current() || !parked(rack.trailer)) return {};
    const Entity buckle=rack.buckles[i];
    if (!same(buckle,Ratchet) || GET_ENTITY_ATTACHED_TO(buckle)!=rack.trailer ||
        !(distance(relative(rack.trailer,buckle),pin(i))<.14f)) return {};
    const int b=belts[i%6].reel;
    const Entity reel=rack.reels[b];
    if (!same(reel,positions[b].key)) return {};
    const Entity parent=GET_ENTITY_ATTACHED_TO(reel);
    const bool fixed=parent==rack.trailer;
    if (!fixed && (parent.valid() || IS_ENTITY_ATTACHED(reel) || !parked(reel))) return {};
    if (!(distance(relative(rack.trailer,reel),positions[b].center)<(fixed?.48f:.38f))) return {};
    return choose({rack.trailer,rack.group,buckle,reel,i},fixed,strap(rack.trailer,rack.group,b));
}
static bool unpin(Entity object,Entity trailer,uint64_t modelKey) {
    if (!same(object,modelKey) || GET_ENTITY_ATTACHED_TO(object)!=trailer) return false;
    game::invoke<void>(ent::DETACH_ENTITY,object,true,true);
    if (!same(object,modelKey) || GET_ENTITY_ATTACHED_TO(object).valid() || IS_ENTITY_ATTACHED(object))
        return false;
    if (GET_ENTITY_COLLISION_DISABLED(object)) SET_ENTITY_COLLISION(object,true,true,false);
    game::invoke<void>(ent::SET_ENTITY_DYNAMIC,object,true);
    PHYSICS::ACTIVATE_PHYSICS(object);
    return true;
}
static bool mount(const Target &t) {
    const Entity h=t.reel, trailer=t.trailer;
    if (!same(trailer,Trailer) || !parked(trailer) || !same(h,positions[t.bay()].key) ||
        game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,trailer,1)!=t.group) return false;
    if (t.release) {
        if (GET_ENTITY_ATTACHED_TO(h)!=trailer) return false;
        if (strap(trailer,t.group,t.bay()).status!=Status::Disabled) return false;
        return unpin(h,trailer,positions[t.bay()].key);
    }
    if (GET_ENTITY_ATTACHED_TO(h)==trailer)
        return distance(relative(trailer,h),positions[t.bay()].center)<.48f;
    if (GET_ENTITY_ATTACHED_TO(h).valid() || IS_ENTITY_ATTACHED(h) || !parked(h)) return false;
    // Keep the reel exactly where the player placed it, including its roll.
    ObjectCargo load{};
    load.object=h;
    load.offset=relative(trailer,h);
    if (!(distance(load.offset,positions[t.bay()].center)<.38f)) return false;
    auto axis=[&](V p) {
        V v=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(trailer,p);
        return V{v.x-load.offset.x,v.y-load.offset.y,v.z-load.offset.z};
    };
    load.forward=axis(point(h,1));
    load.up=axis(point(h,0,0,1));
    if (!(fabsf(load.forward.x)<.18f && fabsf(load.up.x)<.18f &&
          fabsf(distance(load.forward,{})-1)<.02f && fabsf(distance(load.up,{})-1)<.02f)) return false;
    objectCargo::attach(load,trailer);
    return GET_ENTITY_ATTACHED_TO(h)==trailer;
}

#include "FreightStraps.inc"

// A released prop can be attached to the bed again when physics settles.
// Keep the original handles independently of prompt focus or the current
// driver. Never treat an unloaded or missing rope as an explicit release.
struct ReleasedLoads {
    struct Tie { int index; uint32_t key; unsigned points; };
    struct Item {
        Entity trailer{}, group{}, object{};
        uint64_t truckKey{}, modelKey{};
        int slot{};
        uint32_t layout{};
        V home{};
        std::vector<Tie> ties;
        float check{}, sinceRepair{}, cooldown{};
        unsigned repairs{};
        bool verified{}, warned{};
#ifdef MULE_TEST
        Strap (*mock)(int,int){};
#endif
        Strap read(const Tie &tie) const {
            if (!layout) return strap(trailer,group,tie.index);
#ifdef MULE_TEST
            return mock ? mock(tie.index,-1) : Strap{};
#else
            NativeSet s;
            if (!s.bind(trailer,group)) return {};
            return s.inspectKey(layout,tie.key,tie.points);
#endif
        }
        bool open() const {
            if (ties.empty()) return false;
            for (const auto &tie:ties) {
                auto s=read(tie);
                if (s.status!=Status::Disabled || s.mode!=1) return false;
            }
            return true;
        }
        bool current() const {
            return same(trailer,truckKey) && same(object,modelKey) &&
                game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,trailer,slot)==group;
        }
        void report(const char *event) const {
            char line[192];
            snprintf(line,sizeof line,"Freight release: %s layout=%08x object=%llx ties=%u repairs=%u.",
                     event,layout?layout:0x62729c75u,(unsigned long long)object.b,unsigned(ties.size()),repairs);
            logLine(line);
        }
        bool maintain(float dt) {
            sinceRepair+=dt;
            cooldown-=dt;
            // Inspect the actual parent even between the slower rope checks.
            if (!alive(object)) return false;
            auto parent=GET_ENTITY_ATTACHED_TO(object);
            if (parent.valid() && parent!=trailer) return false;
            if (!parent.valid() && (check-=dt)>0) return true;
            if (parent.valid() && cooldown>0) return true;
            check=.12f;
            if (!current() || !open()) return false;
            V at=relative(trailer,object);
            if (!(distance(at,home)<2.5f)) return false;
            if (parent==trailer) {
                if (!parked(trailer)) { cooldown=.12f; return true; }
                // Never strip a different load or a new attachment elsewhere.
                if (!(distance(at,home)<.65f)) return false;
                if (repairs && sinceRepair<.10f) {
                    if (!warned) { report("rapid relatch, backing off"); warned=true; }
                    cooldown=.25f;
                    return true;
                }
                if (!unpin(object,trailer,modelKey)) {
                    if (!warned) { report("detach refused"); warned=true; }
                    cooldown=.5f;
                    return true;
                }
                ++repairs;
                if (repairs<=2 || (repairs & (repairs-1))==0) report("undid bed relatch");
                sinceRepair=0;
                verified=false;
                return true;
            }
            if (IS_ENTITY_ATTACHED(object)) return false;
            // Only keep the original loose load awake while on the bed.
            if (parked(trailer) && distance(at,home)<.65f && parked(object))
                PHYSICS::ACTIVATE_PHYSICS(object);
            if (!verified && sinceRepair>=1.f && !GET_ENTITY_COLLISION_DISABLED(object) &&
                game::invoke<bool>(ent::DOES_ENTITY_HAVE_PHYSICS,object)) {
                verified=true;
                report("free after settling");
            }
            return true;
        }
    };
    std::vector<Item> items;
    void watch(Item item) {
        if (!item.object.valid() || !item.open()) return;
        for (auto &old:items)
            if (old.object==item.object && old.trailer==item.trailer && old.group==item.group) return;
        items.push_back(std::move(item));
    }
    void observe(const Freight &f) {
        if (!f.current()) return;
        for (unsigned i=0;i<f.parts.size();++i) {
            auto &p=f.parts[i];
            if (p.buckle()) continue;
            Item w{};
            w.trailer=f.trailer; w.group=f.group; w.object=p.h; w.home=p.home;
            w.truckKey=f.vehicleKey; w.modelKey=p.modelKey; w.layout=f.layout; w.slot=f.slot;
#ifdef MULE_TEST
            w.mock=f.mock;
#endif
            for (unsigned b=0;b<f.bands.size();++b)
                if (f.bands[b].holds(int(i))) w.ties.push_back({int(b),f.bands[b].key,f.bands[b].points});
            watch(std::move(w));
        }
    }
    void reel(Entity trailer,Entity group,Entity object,int bay) {
        Item w{};
        w.trailer=trailer; w.group=group; w.object=object; w.home=positions[bay].center;
        w.truckKey=Trailer; w.modelKey=positions[bay].key; w.slot=1;
        w.ties.push_back({bay,strapKeys[bay],10});
        watch(std::move(w));
    }
    void tick(float dt,const Target &pending) {
        for (auto it=items.begin();it!=items.end();) {
            // A secure operation mounts before the asynchronous strap appears.
            if (pending.index>=0 && !pending.release && pending.group==it->group && pending.trailer==it->trailer &&
                std::any_of(it->ties.begin(),it->ties.end(),[&](const Tie &t) {
                    return pending.key ? pending.key==t.key : !it->layout && t.index==pending.bay();
                })) { ++it; continue; }
            if (it->maintain(dt)) ++it;
            else it=items.erase(it);
        }
    }
};

struct Control {
    ReleasedLoads loose{};
    Freight freight{};
    Rack rack{};
    Target target{}, pending{};
    NativePrompt world{};
    EntryGuard guard{};
    float scan{}, delay{}, verify{};
    bool releaseFirst=true;
    uiText::Locale language=uiText::Locale::Count;
    void clearAction() {
        if (world.id) world.hide();
        target={};
        releaseFirst=true;
    }
    void reset() {
        clearAction();
        *this={};
    }
    bool waitingForOff{};
    void begin(const Target &t) {
        if (pending.index>=0) return;
        if (t.key) {
            if (freight.start(t)) {
                pending=t;
                verify=3.f;
            } else logLine("Freight straps: cargo or controller changed, action cancelled.");
            return;
        }
        if (!t.release && !mount(t)) {
            logLine("Cable reels: reel not seated, strap unchanged.");
            return;
        }
        const auto belt=strap(t.trailer,t.group,t.bay(),t.release?1:3);
        if (belt.status==Status::Unknown) {
            logLine("Cable reels: strap controller unavailable.");
            return;
        }
        pending=t;
        waitingForOff=t.release;
        verify=3.f;
    }
    void feedback(float dt) {
        if (pending.index<0) return;
        const auto t=pending;
        if (t.key) {
            if (freight.finish(t,verify-=dt)) {
                pending={};
                loose.observe(freight);
            }
            return;
        }
        if (!same(t.reel,positions[t.bay()].key) || !same(t.trailer,Trailer) ||
            game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,t.trailer,1)!=t.group) {
            pending={};
            logLine("Cable reels: group changed before confirmation.");
            return;
        }
        verify-=dt;
        auto state=strap(t.trailer,t.group,t.bay());
        if (waitingForOff && state.status==Status::Disabled) {
            if (!mount(t)) {
                if (GET_ENTITY_ATTACHED_TO(t.reel)==t.trailer)
                    strap(t.trailer,t.group,t.bay(),0);
                pending={};
                logLine("Cable reels: release refused, restored native strap policy.");
                return;
            }
            waitingForOff=false;
            loose.reel(t.trailer,t.group,t.reel,t.bay());
            verify=1.f;
            return;
        }
        if (verify>0 && (t.release || !state.secure() || verify>2.35f)) return;
        pending={};
        const bool mounted=GET_ENTITY_ATTACHED_TO(t.reel)==t.trailer;
        const bool ok=t.release ? !waitingForOff && !mounted && !IS_ENTITY_ATTACHED(t.reel) &&
            state.status==Status::Disabled :
            mounted && state.secure();
        if (waitingForOff && mounted) strap(t.trailer,t.group,t.bay(),0);
        if (!t.release && !ok && state.mode==3) {
            strap(t.trailer,t.group,t.bay(),1);
            loose.reel(t.trailer,t.group,t.reel,t.bay());
        }
        char line[192];
        snprintf(line,sizeof line,"Cable reels: bay=%d %s confirmed=%d mounted=%d strap=%08x present=%d mode=%u physics=%d collision=%d.",
            t.bay()+1,t.release?"release":"secure",ok,mounted,strapKeys[t.bay()],
            state.status==Status::Present,unsigned(state.mode),
            game::invoke<bool>(ent::DOES_ENTITY_HAVE_PHYSICS,t.reel),!GET_ENTITY_COLLISION_DISABLED(t.reel));
        logLine(line);
    }
    void poll(Target next,Ped ped) {
        const bool held=game::invoke<float>(0x13ADF63AA47B2F63ull,0,EnterVehicle)>.5f;
        if (!(next==target)) {
            clearAction();
            target=next;
            delay=fmaxf(delay,.08f);
        }
        if (!held) releaseFirst=false;
        guard.update(next.index>=0,held,true);
        if (next.index<0 || releaseFirst || pending.index>=0 || delay>0) return;
        if (world.id && !world.valid()) {
            world.hide();
            releaseFirst=true;
            delay=.35f;
            return;
        }
        const bool create=!world.id;
        if (create) {
            const V offset=next.key ? next.anchor : relative(next.trailer,next.buckle);
            world.id=game::invoke<int>(RegisterAction,0x86466347u,V{},next.trailer,offset,true,false,0,false);
            if (!world.id || world.id==-1) {
                world.id=0;
                delay=1.f;
                logLine(next.key?"Freight straps: world action refused.":"Cable reels: world action refused.");
                return;
            }
            game::invoke<void>(action::_SET_PLAYER_ACTION_PROMPT_INPUT_WINDOW,world.id,HoldMs);
            game::invoke<void>(action::_SET_PLAYER_ACTION_PROMPT_INTERACT_DISTANCE,world.id,2.35f);
            game::invoke<void>(ActionLabel,world.id,labelHash("INTERACT_USE",true));
            game::invoke<void>(action::_REQUEST_INTERACTION_PRIORITY,world.id,labelHash("PRIORITY_HIGH",true));
        }
        if (create || language!=uiText::current()) {
            language=uiText::current();
            game::invoke<void>(rampText::SetInteractionText,world.id,
                uiText::get(next.key ? (next.release ? uiText::Id::ReleaseStrap : uiText::Id::SecureStrap)
                                     : (next.release ? uiText::Id::ReleaseReel : uiText::Id::SecureReel),language));
        }
        if (create) {
            game::invoke<void>(GrantAction,world.id);
            char line[144];
            if (next.key)
                snprintf(line,sizeof line,"Freight straps: granted=%d handle=%d strap=%08x %s.",
                         world.id,next.index,next.key,next.release?"release":"secure");
            else snprintf(line,sizeof line,"Cable reels: granted=%d side=%s ratchet=%d bay=%d %s.",
                world.id,next.index<6?"left":"right",next.index%6+1,next.bay()+1,next.release?"detach":"secure");
            logLine(line);
            return;
        }
        if (!world.ready && game::invoke<bool>(action::_IS_INTERACTION_READY,world.id,false)) {
            world.ready=true;
            logLine(next.key?"Freight straps: world action ready.":"Cable reels: world action ready.");
        }
        // Only a native completion authorizes a change. A late completion
        // after button-up is valid until this exact station is left.
        if (!game::invoke<bool>(action::_GET_HAS_INTERACTION_BEEN_COMPLETED,world.id)) return;
        logLine(next.key?"Freight straps: native completion.":"Cable reels: native completion.");
        clearAction();
        delay=.80f;
        V player=relative(next.trailer,ped);
        if (!((next.key?freight.selectAt(player):select(rack,player))==next)) return;
        begin(next);
    }
#ifndef MULE_TEST
    // Recover explicit per-rope overrides after a targeted hot switch.
    // Never register a prompt here. Actual player range is checked in locate.
    bool checkedStreamedBed{};
    void checkStreamedBed(Ped ped) {
        checkedStreamedBed=true;
        Entity v=game::invoke<Entity>(0xC9BAE7E4AD0BA2FCull,point(ped),150.f,Trailer,70);
        if (!same(v,Trailer) || !parked(v)) return;
        auto g=game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,v,1);
        if (!g.valid()) return;
        NativeSet s;
        if (!s.bind(v,g)) return;
        Freight check;
        if (s.count==17 && s.inspect(0).status!=Status::Unknown) {
            Rack loaded;
            if (loaded.read(v,g)) for (int i=0;i<5;++i) loose.reel(v,g,loaded.reels[i],i);
            return;
        }
        bool ok=check.read(s,v,g,1);
        if (ok) loose.observe(check);
        unsigned eligible=0;
        if (ok) for (const auto &h:check.handles)
            if (check.selectAt(h.pin).key==check.bands[h.band].key) ++eligible;
        char line[196];
        snprintf(line,sizeof line,"Freight straps: reload check layout=%08x tag=%08x members=%u straps=%u selectable=%u/%u matched=%d.",
                 check.layout,field<unsigned>(s.set,0x9c),s.count,unsigned(check.bands.size()),eligible,
                 unsigned(check.handles.size()),ok);
        logLine(line);
    }
    void locate(Ped ped) {
        // Keep a valid station throughout a hold without polling the VM list.
        if (freight.current() && freight.closest(relative(freight.trailer,ped))>=0 && freight.intact()) return;
        if (rack.current()) {
            int i=closest(relative(rack.trailer,ped));
            if (i>=0 && alive(rack.buckles[i]) && alive(rack.reels[belts[i%6].reel])) return;
        }
        const Entity last=PLAYER::GET_PLAYERS_LAST_VEHICLE();
        alignas(16) Entity hitched{};
        if (alive(last) && IS_ENTITY_A_VEHICLE(last))
            game::invoke<bool>(vise::natives::VEHICLE::GET_VEHICLE_TRAILER_VEHICLE,last,&hitched);
        const V here=point(ped);
        Entity vehicles[68]{hitched,last,game::invoke<Entity>(0xC9BAE7E4AD0BA2FCull,here,12.f,Trailer,70),
                            game::invoke<Entity>(0xC9BAE7E4AD0BA2FCull,here,12.f,uint64_t(0),70)};
        // Copy the VM-owned nearby array before calling any other native.
        const unsigned char *list{};
        PED::GET_PED_NEARBY_VEHICLES(ped,reinterpret_cast<Any>(&list));
        struct Header { uint64_t type; unsigned count,capacity,stride,flags; } h{};
        int length=4;
        if (PoseView::read(list,h) && h.stride==sizeof(Entity) && !(h.flags&1) &&
            h.count<=h.capacity && h.capacity<=2048) {
            unsigned n=std::min(h.count,64u);
            SIZE_T bytes{};
            if (n && ReadProcessMemory(GetCurrentProcess(),list+0x28,vehicles+4,n*sizeof(Entity),&bytes) &&
                bytes==n*sizeof(Entity)) length+=int(n);
        }
        for (int j=0;j<length;++j) {
            const Entity vehicle=vehicles[j];
            if (!vehicle.valid() || std::find(vehicles,vehicles+j,vehicle)!=vehicles+j ||
                !alive(vehicle) || !IS_ENTITY_A_VEHICLE(vehicle) || !parked(vehicle) ||
                distance(point(vehicle),here)>15.f) continue;
            const V player=relative(vehicle,ped);
            if (fabsf(player.x)<.72f || fabsf(player.x)>3.8f || fabsf(player.y)>14.f ||
                fabsf(player.z)>3.5f) continue;
            const int slots=game::invoke<int>(props::_GET_NUM_VEHICLE_PROP_SETS,vehicle);
            for (int slot=0;slot<slots && slot<8;++slot) {
                auto group=game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,vehicle,slot);
                if (!group.valid()) continue;
                NativeSet data;
                if (!data.bind(vehicle,group)) continue;
                if (slot==1 && same(vehicle,Trailer) && data.count==17 &&
                    data.inspect(0).status!=Status::Unknown) {
                    Rack reels;
                    if (closest(player)<0 || !reels.read(vehicle,group)) continue;
                    rack=reels;
                    for (int i=0;i<5;++i) loose.reel(vehicle,group,rack.reels[i],i);
                    freight={};
                    return;
                }
                Freight candidate;
                if (candidate.read(data,vehicle,group,slot) && candidate.closest(player)>=0) {
                    freight=std::move(candidate);
                    rack={};
                    loose.observe(freight);
                    freight.report();
                    return;
                }
            }
        }
        rack={};
        freight={};
    }
    void tick(float dt,bool focused) {
        delay=fmaxf(0.f,delay-dt);
        Ped ped=PLAYER::PLAYER_PED_ID();
        if (alive(ped) && !DLC::GET_IS_LOADING_SCREEN_ACTIVE() &&
            !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && MISC::GET_FRAME_TIME()>0) {
            if (!checkedStreamedBed) checkStreamedBed(ped);
            loose.tick(dt,pending);
            feedback(dt);
        }
        if (!focused || !alive(ped) || CAM::IS_SCREEN_FADED_OUT() || CAM::IS_SCREEN_FADING_OUT() ||
            DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
            MISC::GET_FRAME_TIME()<=0 || IS_ENTITY_DEAD(ped) || !PED::IS_PED_ON_FOOT(ped) ||
            PED::IS_PED_GETTING_INTO_A_VEHICLE(ped) || PED::IS_PED_JACKING(ped) ||
            PED::IS_PED_RAGDOLL(ped) || PED::IS_PED_CLIMBING(ped) || PED::IS_PED_FALLING(ped) ||
            PED::IS_PED_SWIMMING(ped) || game::invoke<bool>(vise::natives::MOBILE::_IS_PED_MOBILE_PHONE_ACTIVE,ped)) {
            clearAction();
            guard={};
            scan=0;
            return;
        }
        if ((scan-=dt)<=0 && pending.index<0) {
            scan=.40f;
            locate(ped);
        }
        if (!rack.trailer.valid() && !freight.trailer.valid() && target.index<0 && !guard.captured) return;
        Target next{};
        if (alive(freight.trailer)) next=freight.selectAt(relative(freight.trailer,ped));
        else if (same(rack.trailer,Trailer)) next=select(rack,relative(rack.trailer,ped));
        poll(next,ped);
    }
#endif
};
static Control control;
} // namespace reelCargo
