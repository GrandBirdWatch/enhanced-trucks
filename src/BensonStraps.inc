// Native tie-downs are separate from the four carrier constraints. Follow
// the bed only at the carrier end. Never cache a writable address across ticks.
struct CarrierStraps {
    struct Ends {
        uint32_t id{}, body[2]{};
        unsigned char *point[2]{};
        V pos[2]{};
    };
    struct Saved {
        uint32_t id{}, body{};
        uintptr_t address{};
        V rest{}, last{};
    } saved[4]{};
    int side = -1;
    float retry{};
    bool reported{}, stopped{};

    static bool resolve(unsigned char *bed, Ends (&all)[4]) {
#ifdef MULE_TEST
        (void)bed;
        ++fake::ropeChecks;
        if (!fake::ropesReady)
            return false;
        for (int i = 0; i < 4; ++i) {
            all[i].id = 10 + i;
            all[i].body[0] = 1;
            all[i].body[1] = 2;
            all[i].pos[0] = fake::tie[i];
            all[i].point[0] = reinterpret_cast<unsigned char *>(&fake::tie[i]);
        }
        return true;
#else
        size_t size{};
        auto image = static_cast<unsigned char *>(getGameImage(&size));
        using P = unsigned char *;
        using GetRope = P (*)(uint32_t);
        auto read = [](P a, auto &out) { return PoseView::read(a, out); };
        P pool{}, data{}, flags{};
        uint32_t count{}, stride{}, capacity{}, ids[4]{};
        if (!bed || !image || size < 0xabbe2f0 || getGameVersion() != 1794606036u ||
            memcmp(image + 0x53c0100, "\x89\xc8\x25\0\0\x3e\0\x3d\0\0\x08\0", 12) ||
            !read(bed + 0xd14, count) || count != 4 || !read(bed + 0xd18, ids) ||
            !read(image + 0xabbe2e8, pool) || !pool || !read(pool, data) || !data ||
            !read(pool + 8, stride) || stride != 0x110 || !read(pool + 12, capacity) ||
            capacity > 0x1ffff || !read(pool + 0x28, flags) || !flags)
            return false;
        for (int i = 0; i < 4; ++i) {
            auto &e = all[i];
            e.id = ids[i];
            unsigned index = e.id & 0x1ffff;
            uint32_t flag{}, object{}, n{};
            P owner{}, rope{}, points{}, vt{};
            if (index >= capacity || !read(flags + index * 4, flag) ||
                (flag & 0x7ffffff) != ((e.id & ~0x1ffffu) | 0x1ffffu))
                return false;
            P entity = data + stride * index;
            if (!read(entity + 0x9c, object) || (object & 0x3e0000) != 0x80000)
                return false;
            P component = reinterpret_cast<GetRope>(image + 0x53c0100)(object);
            if (!component || !read(component + 8, owner) || owner != entity ||
                !read(component + 0x18, rope) || !rope || !read(rope, vt) || vt != image + 0x638d570 ||
                !read(rope + 0x44, n) || n != 2 || !read(rope + 0x48, points) || !points ||
                (uintptr_t(points) & 15))
                return false;
            for (int j = 0; j < 2; ++j) {
                e.point[j] = points + j * 0x120;
                if (!read(e.point[j], e.pos[j]) || !read(e.point[j] + 0x30, e.body[j]))
                    return false;
            }
        }
        return true;
#endif
    }
    static bool carrierEnd(const Ends (&all)[4], int j) {
        float lo = 0, hi = -6;
        int left = 0;
        for (auto &e : all) {
            auto p = e.pos[j];
            if (e.body[j] != all[0].body[j] || e.body[j] == e.body[1-j] ||
                !(fabsf(p.x) > .35f && fabsf(p.x) < 1.65f && p.y > -6.2f && p.y < .7f &&
                  fabsf(p.z) < 1.5f))
                return false;
            left += p.x < 0;
            lo = fminf(lo, p.y);
            hi = fmaxf(hi, p.y);
        }
        return left == 2 && lo < -2.6f && hi - lo > 1.f;
    }
    bool update(const Ends (&all)[4], V pivot, float t, float tilt = nominalTilt,
              const DeckSpec &spec = standardBed) {
        if (side < 0) {
            bool a = carrierEnd(all, 0), b = carrierEnd(all, 1);
            if (a == b)
                return false;
            side = b ? 1 : 0;
            for (int i = 0; i < 4; ++i) {
                auto &e = all[i];
                saved[i] = {e.id, e.body[side], uintptr_t(e.point[side]), e.pos[side], e.pos[side]};
            }
            logLine("Benson straps: tracking 4/4 native truck ends.");
        }
        for (int i = 0; i < 4; ++i) {
            auto &e = all[i];
            auto &s = saved[i];
            if (e.id != s.id || e.body[side] != s.body || uintptr_t(e.point[side]) != s.address ||
                memcmp(&e.pos[side], &s.last, 12))
                return false;
        }
        for (int i = 0; i < 4; ++i) {
            auto &s = saved[i];
            Pose p{};
            p.p = s.rest;
            auto next = t > 0 ? roll(p, pivot, t, tilt, spec).p : s.rest;
            if (memcmp(&next, &s.last, 12)) {
                memcpy(all[i].point[side], &next, 12);
                s.last = next;
            }
        }
        return true;
    }
    // Retry only while the game is still creating the four ropes. Once
    // applied, their local coordinates stay valid until the next bed motion.
    bool idle(float dt) {
        return side >= 0 || stopped || (retry -= dt) > 0;
    }
    void move(unsigned char *bed, V pivot, float t, float tilt = nominalTilt,
              const DeckSpec &spec = standardBed) {
        if (stopped || (!t && side < 0))
            return;
        Ends all[4]{};
        if (!resolve(bed, all)) {
            retry = .25f;
            if (!reported)
                logLine("Benson straps: waiting for native ropes.");
            reported = true;
            return;
        }
        if (side < 0) {
            for (auto &e : all) {
                char msg[160];
                auto a = e.pos[0], b = e.pos[1];
                snprintf(msg, sizeof msg, "Benson straps: %08x (%.3f %.3f %.3f) %08x (%.3f %.3f %.3f)",
                         e.body[0], a.x, a.y, a.z, e.body[1], b.x, b.y, b.z);
                logLine(msg);
            }
        }
        if (!update(all, pivot, t, tilt, spec)) {
            stopped = true;
            logLine("Benson straps: unverified or changed ends, skipped.");
        }
    }
};
