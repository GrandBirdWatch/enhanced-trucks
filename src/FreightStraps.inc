// Vehicle prop-set tie-downs in 1.0.2.1. A rope can cross several
// independent props, and a single pallet can have more than one restraint.
struct Freight {
    static constexpr uint32_t Yellow=0x91b54a4b;
    struct Part {
        Entity h{};
        uint64_t id{}, modelKey{};
        V home{};
        bool buckle() const { return modelKey==Ratchet; }
    };
    struct Band {
        uint32_t key{};
        unsigned points{};
        std::vector<int> loads;
        bool holds(int part) const {
            return std::find(loads.begin(),loads.end(),part)!=loads.end();
        }
    };
    struct Handle { int band{}, part{}; V pin{}; };
    Entity trailer{},group{};
    uint64_t vehicleKey{};
    uint32_t layout{};
    int slot{};
    std::vector<Part> parts;
    std::vector<Band> bands;
    std::vector<Handle> handles;
    int find(uint64_t id,uint64_t key) const {
        for (unsigned i=0;i<parts.size();++i)
            if (parts[i].id==id && parts[i].modelKey==key) return int(i);
        return -1;
    }
    bool link(int band,int part) {
        if (part<0) return false;
        const auto &p=parts[part];
        if (!p.buckle() && !bands[band].holds(part)) bands[band].loads.push_back(part);
        return true;
    }
    void complete() {
        // A few stock loads route every point through the two ratchets.
        // Only infer a payload when there is exactly one possible object.
        int sole=-1;
        for (unsigned i=0;i<parts.size();++i) if (!parts[i].buckle()) {
            if (sole>=0) { sole=-1; break; }
            sole=int(i);
        }
        if (sole>=0) for (auto &b:bands) if (b.loads.empty()) b.loads.push_back(sole);
        // Prefer a physical ratchet to a rope end fixed to a pallet. Keep
        // the native end itself for loads without any separate hardware.
        // Several straps can reference one ratchet with different local
        // offsets. Snap only an actual coincident end to the handle.
        for (auto &h:handles) {
            float best=.20f; int snap=-1;
            for (unsigned i=0;i<parts.size();++i) {
                const auto &p=parts[i];
                if (!p.buckle() || h.pin.x*p.home.x<=0) continue;
                const float gap=distance(p.home,h.pin);
                if (gap<best) { best=gap; snap=int(i); }
            }
            if (snap>=0) { h.part=snap; h.pin=parts[snap].home; }
        }
        // Spare handles on a row operate the closest actual strap on that side.
        const auto linked=handles.size();
        for (unsigned i=0;i<parts.size();++i) if (parts[i].buckle()) {
            int best=-1;
            float gap=1.02f;
            for (unsigned j=0;j<linked;++j) {
                const auto &h=handles[j];
                if (distance(h.pin,parts[i].home)<.20f) { best=-1; break; }
                if (h.pin.x*parts[i].home.x<=0) continue;
                float d=fabsf(h.pin.y-parts[i].home.y);
                if (d<gap) { best=h.band; gap=d; }
            }
            if (best>=0) handles.push_back({best,int(i),parts[i].home});
        }
    }
    int closest(V player) const {
        float best=2.35f;
        int pick=-1;
        for (unsigned i=0;i<handles.size();++i) {
            auto p=handles[i].pin;
            if (p.x*player.x<0 || fabsf(player.x)<.72f || fabsf(p.y-player.y)>1.05f ||
                fabsf(p.x-player.x)>1.65f || fabsf(p.z-player.z)>2.15f) continue;
            float d=distance(p,player);
            if (d<best) { best=d; pick=int(i); }
        }
        return pick;
    }
#ifndef MULE_TEST
    bool read(NativeSet &s,Entity truck,Entity set,int index) {
        trailer=truck; group=set; slot=index; vehicleKey=model(truck);
        // The same placement table used by the engine at B0094. The
        // runtime array of props can have a completely different order.
        auto pool=s.image+0xabcc4b8;
        unsigned id=field<unsigned>(s.set,0x58,~0u)&0x3fffff;
        auto table=field<Ptr>(pool,0x38),bits=field<Ptr>(pool,0x60);
        if (!table || !bits || id>=field<unsigned>(pool,0x44) ||
            field<unsigned>(pool,0x40)!=16 || !(field<unsigned char>(bits,id/8)&(1u<<(id%8)))) return false;
        auto row=table+id*16;
        auto head=field<Ptr>(field<Ptr>(row,0),0);
        auto placements=field<Ptr>(head,0x10);
        layout=field<unsigned>(row,8);
        if (!layout || !placements || field<unsigned>(head,12)!=layout ||
            field<unsigned short>(head,0x18)!=s.count) return false;
        auto buckets=field<Ptr>(s.manager,8);
        const auto capacity=field<unsigned>(s.manager,0);
        if (!buckets || !capacity || capacity>32 || !field<unsigned>(s.manager,4)) return false;
        for (unsigned j=0;j<s.count;++j) {
            auto a=placements+j*0x90;
            Part p{};
            p.id=field<uint64_t>(a,8);
            p.modelKey=field<uint64_t>(a,0x20);
            if (!p.id || !p.modelKey || !PoseView::read(a+0x38,p.home) ||
                !(distance(p.home,{})<25.f)) return false;
            parts.push_back(p);
        }
        for (unsigned j=0;j<capacity;++j) {
            auto block=buckets+j*0x110;
            unsigned char tags[16]{};
            if (!PoseView::read(block,tags)) return false;
            for (int k=0;k<16;++k) if (tags[k]<128) {
                auto entry=block+16+k*16;
                auto record=field<Ptr>(entry,8);
                if (field<Ptr>(record,0)!=s.image+0x638d7b0) return false;
                auto def=field<Ptr>(record,0x20);
                if (field<unsigned>(def,0xd8)!=Yellow) continue;
                auto key=field<unsigned>(def,0), n=field<unsigned>(def,0x14c);
                auto pts=field<Ptr>(def,0x150);
                if (!pts || !key || n<2 || n>64 || field<Ptr>(entry,0)!=def ||
                    s.inspectKey(layout,key,n).status==Status::Unknown) return false;
                int band=int(bands.size());
                bands.push_back({key,n,{}});
                for (unsigned j2=0;j2<n;++j2) {
                    auto a=pts+0xc0*j2;
                    int part=find(field<uint64_t>(a,0x20),field<uint64_t>(a,0x28));
                    if (!link(band,part)) return false;
                    if (j2==0 || j2+1==n) {
                        V offset{};
                        if (!PoseView::read(a,offset)) return false;
                        handles.push_back({band,part,offset});
                    }
                }
            }
        }
        if (bands.empty() || handles.empty()) return false;
        for (unsigned i=0;i<s.count;++i) {
            uint64_t placement{};
            Entity member=s.member(i,&placement);
            if (!alive(member) || !game::invoke<bool>(ent::IS_ENTITY_AN_OBJECT,member)) return false;
            int part=find(placement,model(member));
            if (part<0 || parts[part].h.valid()) return false;
            auto &p=parts[part];
            p.h=member;
            if (GET_ENTITY_ATTACHED_TO(member)==truck) p.home=relative(truck,member);
            else if (p.buckle()) return false;
        }
        for (auto &h:handles) {
            auto &p=parts[h.part];
            V end=GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(p.h,h.pin);
            V src=relative(truck,p.h), local=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(truck,end);
            h.pin={p.home.x+local.x-src.x,p.home.y+local.y-src.y,p.home.z+local.z-src.z};
        }
        complete();
        return s.bind(truck,set) && s.count==parts.size();
    }
    void report() const {
        char line[180];
        snprintf(line,sizeof line,"Freight straps: bound layout=%08x slot=%d members=%u straps=%u handles=%u.",
            layout,slot,unsigned(parts.size()),unsigned(bands.size()),unsigned(handles.size()));
        logLine(line);
    }
#endif
    bool current() const {
        return same(trailer,vehicleKey) && group.valid() &&
            game::invoke<Entity>(props::_GET_VEHICLE_PROP_SET,trailer,slot)==group;
    }
    bool intact() const {
        for (auto &p:parts) if (!alive(p.h)) return false;
        return true;
    }
#ifdef MULE_TEST
    Strap (*mock)(int,int){};
#endif
    Strap state(int index,int change=-1) const {
#ifdef MULE_TEST
        return mock ? mock(index,change) : Strap{};
#else
        NativeSet s;
        if (!s.bind(trailer,group) || s.count!=parts.size()) return {};
        auto &b=bands[index];
        return s.inspectKey(layout,b.key,b.points,change);
#endif
    }
    bool freeAfter(int part,int band) const {
        for (unsigned i=0;i<bands.size();++i)
            if (int(i)!=band && bands[i].holds(part) && state(i).status!=Status::Disabled) return false;
        return true;
    }
    bool seated(const Part &p,bool allowLoose) const {
        if (!same(p.h,p.modelKey) || !(distance(relative(trailer,p.h),p.home)<.38f)) return false;
        auto parent=GET_ENTITY_ATTACHED_TO(p.h);
        return parent==trailer || (allowLoose && !parent.valid() && !IS_ENTITY_ATTACHED(p.h) && parked(p.h));
    }
    Target selectAt(V player) const {
        int i=closest(player);
        if (i<0 || !current() || !parked(trailer)) return {};
        auto &h=handles[i];
        auto &p=parts[h.part];
        if (p.buckle() && !seated(p,false)) return {};
        const auto belt=state(h.band);
        if (belt.busy()) return {};
        auto &b=bands[h.band];
        for (int part:b.loads) if (!seated(parts[part],!belt.secure())) return {};
        return {trailer,group,p.h,{},i,belt.secure(),b.key,h.pin};
    }
    bool attach(const Part &p) const {
        if (!seated(p,true)) return false;
        if (GET_ENTITY_ATTACHED_TO(p.h)==trailer) return true;
        ObjectCargo obj{};
        obj.object=p.h;
        obj.offset=relative(trailer,p.h);
        auto axis=[&](V q) {
            V v=GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(trailer,q);
            return V{v.x-obj.offset.x,v.y-obj.offset.y,v.z-obj.offset.z};
        };
        obj.forward=axis(point(p.h,1));
        obj.up=axis(point(p.h,0,0,1));
        if (!(fabsf(distance(obj.forward,{})-1)<.02f && fabsf(distance(obj.up,{})-1)<.02f)) return false;
        objectCargo::attach(obj,trailer);
        return GET_ENTITY_ATTACHED_TO(p.h)==trailer;
    }
    bool detach(const Part &p) const {
        if (!seated(p,false)) return false;
        return unpin(p.h,trailer,p.modelKey);
    }
    unsigned prior{};
    std::vector<int> changed;
    void rollback(bool release) {
        for (auto id:changed) {
            if (release) attach(parts[id]);
            else detach(parts[id]);
        }
        changed.clear();
    }
    bool start(const Target &t) {
        if (t.index<0 || unsigned(t.index)>=handles.size() || t.trailer!=trailer || t.group!=group ||
            !current() || !parked(trailer) || !intact()) return false;
        const int band=handles[t.index].band;
        auto &b=bands[band];
        const auto old=state(band);
        if (old.busy() || t.key!=b.key || old.secure()!=t.release) return false;
        prior=old.mode;
        changed.clear();
        for (int part:b.loads) if (!seated(parts[part],!t.release)) return false;
        if (!t.release) for (int part:b.loads) {
            if (GET_ENTITY_ATTACHED_TO(parts[part].h)==trailer) continue;
            if (!attach(parts[part])) { rollback(false); return false; }
            changed.push_back(part);
        }
        if (state(band,t.release?1:3).status==Status::Unknown) {
            rollback(t.release);
            return false;
        }
        return true;
    }
    bool finish(const Target &t,float left) {
        if (!current() || t.trailer!=trailer || t.group!=group) {
            logLine("Freight straps: group changed during operation.");
            changed.clear();
            return true;
        }
        int band=handles[t.index].band;
        auto &b=bands[band];
        auto now=state(band);
        bool ok=t.release ? now.status==Status::Disabled : now.secure();
        if (left>0 && (!ok || (!t.release && left>2.35f))) return false;
        if (ok && t.release && !parked(trailer)) ok=false;
        if (ok) for (int part:b.loads)
            if (!seated(parts[part],false)) { ok=false; break; }
        if (ok && t.release) for (int part:b.loads) {
            if (!freeAfter(part,band)) continue;
            if (!detach(parts[part])) { ok=false; break; }
            changed.push_back(part);
        }
        if (!ok) {
            if (t.release) rollback(true);
            if (now.mode==(t.release?1:3)) state(band,int(prior));
            if (!t.release && (now.status==Status::Absent || state(band).status==Status::Disabled)) rollback(false);
        }
        char msg[172];
        snprintf(msg,sizeof msg,"Freight straps: layout=%08x strap=%08x %s switch=%d present=%d cargo=%u changed=%u.",
                 layout,b.key,t.release?"release":"secure",ok,now.status==Status::Present,
                 unsigned(b.loads.size()),unsigned(changed.size()));
        logLine(msg);
        changed.clear();
        return true;
    }
};
