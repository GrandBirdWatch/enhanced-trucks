// D7700 1.0.2.1. Only dispatch the driver's articulated-arm component.
// No seat changes, character attachment, global binding changes or joint animation.
namespace basket {
constexpr uint32_t part = 0xfae7ebc4, bucket = 0xab1e54b5;
constexpr float rad = 0.01745329252f;

static V cross3(V a, V b) {
    return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x};
}
static V localPoint(const Pose &pose, V p) {
    V v{p.x-pose.p.x, p.y-pose.p.y, p.z-pose.p.z};
    V q{-pose.q.x, -pose.q.y, -pose.q.z};
    V u = cross3(q, v), w = cross3(q, u);
    return {v.x+2*(pose.q._w*u.x+w.x), v.y+2*(pose.q._w*u.y+w.y), v.z+2*(pose.q._w*u.z+w.z)};
}
static bool inside(V p) {
    // Bucket origin is the arm pin. The standing surface is 0.836 m below it.
    // The widened floor spans x=-.682..+.673, y=-1.856..-.299.
    // Include the whole deck with room for the ped origin to shift near a rail.
    return fabsf(p.x) < .81f && p.y < .04f && p.y > -2.03f &&
           p.z > -1.06f && p.z < .36f;
}
// Transform the centre of the actual deck from the live basket pose to the
// truck frame. Never use terrain height, the truck origin or a saved world Z.
static V floorCentre(const Pose &pin, float y = -1.078f) {
    const V q{pin.q.x,pin.q.y,pin.q.z}, v{0,y,-.836f};
    const auto u = cross3(q,v), w = cross3(q,u);
    return {pin.p.x+v.x+2*(pin.q._w*u.x+w.x),
            pin.p.y+v.y+2*(pin.q._w*u.y+w.y),
            pin.p.z+v.z+2*(pin.q._w*u.z+w.z)};
}

struct Recovery {
    uint64_t deadline{};
    bool down(V pos, bool fallen) const {
        return inside(pos) && (pos.z < -.46f || fallen);
    }
    bool due(bool stuck, uint64_t now) {
        if (!stuck) {
            deadline = 0;
            return false;
        }
        // Use real milliseconds, independent of the capped animation timestep.
        if (!deadline)
            deadline = now + 5000;
        if (now < deadline)
            return false;
        deadline = 0;
        return true;
    }
};

static void standPlayer(Ped player, V floor, bool ragdoll) {
    namespace n = vise::natives;
    // End active physics before resetting the capsule. No long-lived changes
    // to collision, player control or ragdoll permissions.
    if (ragdoll)
        game::invoke<void>(n::PED::SET_PED_CAN_RAGDOLL,player,false);
    game::invoke<void>(n::TASK::CLEAR_PED_TASKS_IMMEDIATELY,player,true,true);
    floor.z += 1.02f;
    SET_ENTITY_COORDS_NO_OFFSET(player,floor,false,false,true,0.f);
    game::invoke<void>(n::ENTITY::SET_ENTITY_VELOCITY,player,V{});
    game::invoke<bool>(n::PED::FORCE_PED_MOTION_STATE,player,0x9072a713u,true,0,true);
    TASK::TASK_STAND_STILL(player,600);
    if (ragdoll)
        game::invoke<void>(n::PED::SET_PED_CAN_RAGDOLL,player,true);
}

struct Switch {
    bool active{}, release{};
    // The completion press must not cancel the mode again.
    bool update(bool held, bool completed, bool freshPress) {
        if (release) {
            if (!held && !completed)
                release = false;
            return false;
        }
        if (!completed && !(active && freshPress))
            return false;
        active = !active;
        release = true;
        return true;
    }
};

using Ptr = unsigned char *;
constexpr Hash use = 0xf2bb78bb, handbrake = 0x65d24c98;
constexpr struct { int slot; Hash control; } bindings[] = {
    {0x2cb8, 0xf1e2852c}, {0x2f10, 0xeadf6a33},
    {0x2f14, 0xda3b1676}, {0x2f18, 0x231477f0}
};
constexpr Hash moveLR = 0x4d8fb4c1, moveUD = 0xfda83190;
enum Channel { Turn, Upper, Tilt, Lift, Brake, Channels };
struct Inputs {
    float value[Channels]{};
    uint32_t physical[Channels]{};
    unsigned mirrors{};
    void accept(int i, float v) {
        if (isfinite(v) && fabsf(v) <= 1.01f && fabsf(v) > fabsf(value[i]))
            value[i] = std::clamp(v,-1.f,1.f);
    }
    // Only use a device fallback for the matching stock binding. Keep the
    // native axis direction and let the arm apply its own threshold.
    void fallback(float x, float y, bool square, bool cross) {
        if (physical[Turn] == 0x3010 && fabsf(value[Turn]) < .01f)
            accept(Turn,x);
        if (physical[Lift] == 0x3011 && fabsf(value[Lift]) < .01f)
            accept(Lift,y);
        if (physical[Upper] == 0x3007 && square)
            value[Upper] = 1;
        if (physical[Brake] == 0x3006 && cross)
            value[Brake] = 1;
    }
};

// Verified against both directions of the game's left-stick events (1.0.2.1).
// MOVE_LR/UD themselves go silent when walking is suppressed. These three
// pairs retain signed X/Y. Half-axis actions instead report positive travel
// on either side of centre, so give each direction an explicit sign.
struct Stick {
    float signedAxis[2]{}, halfAxis[2]{};
    void read(Hash key, uint32_t physical, uint32_t event, float value) {
        if ((physical != 0x3010 && physical != 0x3011) || event != ((physical<<8)|1) ||
            !isfinite(value) || fabsf(value)>1.01f)
            return;
        const int axis = physical-0x3010;
        constexpr Hash pairs[][2] = {{0x53391c87,0xefd855c7}, {0x1f8eef84,0x5418d8ab},
                                     {0xfb56dd5b,0x091178d0}};
        for (const auto &pair : pairs) {
            if (pair[axis] == key) {
                if (fabsf(value)>fabsf(signedAxis[axis]))
                    signedAxis[axis] = value;
                return;
            }
        }
        if (value <= 0)
            return;
        if ((!axis && key==0x7065027d) || (axis && (key==0xa5bdcd3c || key==0x8fd015d8)))
            halfAxis[axis] = -value;
        if ((!axis && key==0xb4e465b4) || (axis && key==0xd27782e3))
            halfAxis[axis] = value;
    }
    void apply(Inputs &out) const {
        for (int i=0; i<2; ++i) {
            const int ch = i ? Lift : Turn;
            if (out.physical[ch] != 0x3010u+i || out.value[ch] != 0)
                continue;
            float v = signedAxis[i] ? signedAxis[i] : halfAxis[i];
            if (v) {
                out.accept(ch,v);
                out.mirrors |= (signedAxis[i] ? 1u : 4u) << i;
            }
        }
    }
};

// This call-local bank is read by the game's driver method. The on-foot
// movement exclusions must never invalidate its selectors or scale its axes.
struct alignas(16) InputView {
    static constexpr int stride = 0x160;
    unsigned char bytes[0x2f20]{}, records[5][stride]{};
    InputView() = default;
    InputView(const InputView &) = delete;
    InputView &operator=(const InputView &) = delete;

    void fill(const Inputs &input, uint8_t generation) {
        const uint32_t count = 5, one = 1;
        const float gain = 1.f;
        Ptr bank = records[0];
        memcpy(bytes+0x300,&count,4);
        memcpy(bytes+0x308,&bank,sizeof bank);
        bytes[0x2a45] = generation;
        for (int i=0; i<4; ++i) {
            Ptr r = records[i+1], state = r+0xe0;
            uint32_t handle = (uint32_t(generation)<<16) | uint32_t(i+1);
            memcpy(bytes+bindings[i].slot,&handle,4);
            memcpy(r+0xd4,&one,4);
            memcpy(r+0xd8,&state,sizeof state);
            memcpy(r+0xe4,&input.value[i],4);
            memcpy(r+0x110,&gain,4);
            r[0x115] = 1;
            memcpy(r+0x118,&one,4);
            memcpy(r+0x128,&bindings[i].control,4);
            r[0x158] = 2;
        }
    }
};

static bool sample(Ptr input, Ptr records, uint32_t count, uint8_t generation, Inputs &out) {
    if (!generation || count < 5 || count > 4096 || !records)
        return false;
    auto word = [](Ptr p) { uint32_t n{}; memcpy(&n,p,4); return n; };
    const auto record = [&](uint32_t i) { return records+InputView::stride*i; };
    for (int i=0; i<4; ++i) {
        auto handle = word(input+bindings[i].slot);
        auto n = handle & 0xffff;
        if (uint8_t(handle>>16) != generation || !n || n >= count ||
            word(record(n)+0x128) != bindings[i].control)
            return false;
        out.physical[i] = word(record(n)+0x28);
    }
    for (uint32_t n=1; n<count; ++n) {
        if (word(record(n)+0x128) == handbrake) {
            out.physical[Brake] = word(record(n)+0x28);
            break;
        }
    }
    Stick stick{};
    // On foot the vehicle channels are usually inactive. A single button can
    // own dozens of actions, most of which read zero even when it is held.
    for (uint32_t n=1; n<count; ++n) {
        Ptr r = record(n);
        if (!(r[0x158]&2))
            continue;
        auto key = word(r+0x128), physical = word(r+0x28);
        float v{};
        memcpy(&v,r+0xe4,4);
        if (!v)
            continue;
        stick.read(key,physical,word(r+0xe0),v);
        // Several actions on the same stick report opposite signs at exactly
        // the same magnitude. Never choose an axis by device ID alone.
        if (key == bindings[Turn].control || (key == moveLR && physical == out.physical[Turn]))
            out.accept(Turn,v);
        if (key == bindings[Lift].control || (key == moveUD && physical == out.physical[Lift]))
            out.accept(Lift,v);
        for (int i : {Upper, Brake}) {
            if (key == (i == Brake ? handbrake : bindings[i].control) ||
                (physical && physical == out.physical[i] && (word(r+0xe0)>>8) == physical))
                out.accept(i,v);
        }
    }
    stick.apply(out);
    return true;
}

// Driver actions are filtered by the seat's player-action context. Use the
// game's HUD prompt list directly, with the same action bindings and GXT keys.
// The entry hold remains a world interaction. Active prompts have no world
// anchor and are removed as a group when the operator leaves the station.
namespace hud = vise::natives::HUD;
struct DriverHud {
    struct Row {
        int id{};
        Hash control{}, label{};
        void hide() {
            if (id && game::host)
                game::invoke<void>(hud::_UI_PROMPT_DELETE,id);
            *this = {};
        }
        bool show(Hash key, Hash text, bool hold = false) {
            if (id && (control != key || !game::invoke<bool>(hud::_UI_PROMPT_IS_VALID,id)))
                hide();
            if (!id) {
                id = game::invoke<int>(hud::_UI_PROMPT_REGISTER_BEGIN);
                if (!id || id == -1) {
                    id = 0;
                    return false;
                }
                // As in the game's Leave prompt, allow the icon on foot even
                // when the action is normally available only to a driver.
                game::invoke<void>(hud::_UI_PROMPT_SET_TYPE,id,7);
                game::invoke<void>(hud::_UI_PROMPT_SET_TYPE,id,17);
                if (game::invoke<int>(hud::_UI_PROMPT_SET_CONTROL_ACTION,id,key) != 0) {
                    hide();
                    return false;
                }
                if (hold)
                    game::invoke<void>(hud::UI_PROMPT_SET_HOLD_MODE,id,HoldMs);
                else
                    game::invoke<void>(hud::_UI_PROMPT_SET_STANDARD_MODE,id,0);
                game::invoke<void>(hud::UI_PROMPT_SET_TEXT,id,text);
                game::invoke<void>(hud::_UI_PROMPT_END_REGISTRATION,id);
                if (!game::invoke<bool>(hud::_UI_PROMPT_IS_VALID,id)) {
                    hide();
                    return false;
                }
                control = key;
                label = text;
                game::invoke<void>(hud::_UI_PROMPT_SET_ENABLED,id,true);
                game::invoke<void>(hud::_UI_PROMPT_SET_VISIBLE,id,true);
            } else if (label != text) {
                game::invoke<void>(hud::UI_PROMPT_SET_TEXT,id,text);
                label = text;
            }
            return game::invoke<bool>(hud::_UI_PROMPT_IS_PROMPT_ENABLED,id);
        }
    } lift, upper, turn, exit;
    Hash exitLabel{};
    unsigned update(bool single, bool rotating) {
        if (!exitLabel) {
            exitLabel = labelHash("VEH_EXIT_ARTICULATED_ARM_MODE",true);
            if (!game::invoke<bool>(0x8BA6C1B45C849525ull,exitLabel))
                exitLabel = labelHash("VEH_EXIT_ARTICULATED_ARM_MODE",false);
        }
        unsigned mask = lift.show(bindings[Lift].control,single ? 0x0f3dddc7 : 0x7bb14569);
        if (upper.show(bindings[Upper].control,0xa7ab69eb))
            mask |= 2;
        if (turn.show(rotating ? bindings[Turn].control : handbrake,rotating ? 0x92a8d0d0 : 0xecd5ecc3))
            mask |= 4;
        if (exit.show(use,exitLabel))
            mask |= 8;
        return mask;
    }
    bool tapped() const {
        return exit.id && game::invoke<bool>(hud::_UI_PROMPT_IS_JUST_PRESSED,exit.id);
    }
    void hide() {
        lift.hide();
        upper.hide();
        turn.hide();
        exit.hide();
        exitLabel = 0;
    }
};

// The standalone action follows the truck transform. Rebind its local offset
// when the crane moves the hinge, keeping the button's hold time across rebinds.
struct Interaction {
    DriverHud::Row fallback{};
    Entity truck{};
    V offset{};
    int id{};
    Hash label{};
    float elapsed{}, retry{};

    void removeWorldAction() {
        if (id > 0 && game::host)
            game::invoke<void>(vise::natives::PLAYER::_UNREGISTER_STANDALONE_INTERACTION,id);
        id = 0;
    }
    void hide() {
        removeWorldAction();
        fallback.hide();
        *this = {};
    }
    bool poll(Entity vehicle, V hinge, bool down, float dt) {
        namespace action = vise::natives::PLAYER;
        if (!label) {
            label = labelHash("VEH_ENTER_ARTICULATED_ARM_MODE",true);
            if (!game::invoke<bool>(0x8BA6C1B45C849525ull,label))
                label = labelHash("VEH_ENTER_ARTICULATED_ARM_MODE",false);
            if (!game::invoke<bool>(0x8BA6C1B45C849525ull,label))
                label = labelHash("INTERACT_USE",true);
        }
        const V drift{hinge.x-offset.x,hinge.y-offset.y,hinge.z-offset.z};
        if (truck != vehicle || (id && drift.x*drift.x+drift.y*drift.y+drift.z*drift.z > .08f*.08f)) {
            removeWorldAction();
            truck = vehicle;
            retry = 0;
        }
        const bool valid = id && game::invoke<bool>(0xBF3072E0CFFAE89Eull,id);
        if (!valid && (retry -= dt) <= 0) {
            offset = hinge;
            id = game::invoke<int>(RegisterAction,0x86466347u,V{},truck,offset,true,false,0,false);
            if (id > 0) {
                game::invoke<void>(action::_SET_PLAYER_ACTION_PROMPT_INPUT_WINDOW,id,HoldMs);
                game::invoke<void>(action::_SET_PLAYER_ACTION_PROMPT_INTERACT_DISTANCE,id,2.5f);
                game::invoke<void>(ActionLabel,id,label);
                game::invoke<void>(action::_REQUEST_INTERACTION_PRIORITY,id,labelHash("PRIORITY_HIGH",true));
                game::invoke<void>(GrantAction,id);
            } else {
                id = 0;
            }
            retry = .5f;
        }
        if (id && game::invoke<bool>(action::_IS_INTERACTION_READY,id,false)) {
            fallback.hide();
            if (game::invoke<bool>(action::_GET_HAS_INTERACTION_BEEN_COMPLETED,id))
                return true;
        } else if (fallback.show(use,label,true) &&
                   game::invoke<bool>(hud::_UI_PROMPT_HAS_HOLD_MODE_COMPLETED,fallback.id)) {
            return true;
        }
        elapsed = down ? elapsed+dt : 0.f;
        return elapsed >= HoldMs*.001f;
    }
};

// Bit 0 allows the game's articulated-arm driver to read INPUT 0xEADF6A33.
// Never turn off an option already enabled by the game or restore unrelated bits.
struct UpperSwitch {
    bool owned{};
    void enable(uint8_t &flags) {
        if (!(flags & 1)) {
            flags |= 1;
            owned = true;
        }
    }
    void restore(uint8_t &flags) {
        if (owned)
            flags &= ~1u;
        owned = false;
    }
};

#ifndef MULE_TEST
struct Rig {
    unsigned char *arm{}, *vehicle{}, *joints{};
    uint32_t id{};
    // Validate the owner and the four individual joints, including the
    // automatic basket. A bone index alone is not a control channel.
    bool valid(unsigned char *expected) const {
        if (!arm || !vehicle || !joints || !expected)
            return false;
        using P = unsigned char *;
        P table{}, owner{}, data{};
        uint32_t index{}, config[5]{};
        short count{};
        if (!PoseView::read(arm, table) || table != expected || !PoseView::read(arm + 0x10, owner) ||
            owner != vehicle || !PoseView::read(owner + 0x9c, index) || index != id ||
            !PoseView::read(arm + 0x18, count) || count != 4 || !PoseView::read(arm + 0x20, data) ||
            data != joints || !PoseView::read(arm + 0x38, config) || config[0] != 0 || config[1] != 1 ||
            config[2] != 2 || config[3] != 1 || config[4] != 0xab1e54b5)
            return false;
        constexpr float lo[] = {-180, 0, -130, -90}, hi[] = {180, 70, 0, 50};
        for (int i = 0; i < 4; ++i) {
            float limits[2]{};
            if (!PoseView::read(data + 72 * i + 0x3c, limits) ||
                !(fabsf(limits[0] - hi[i] * rad) < .002f && fabsf(limits[1] - lo[i] * rad) < .002f))
                return false;
        }
        return true;
    }
};

static unsigned char *image() {
    size_t size{};
    auto p = static_cast<unsigned char *>(getGameImage(&size));
    return p && size == 184995840 && getGameVersion() == 1794606036u &&
                   !memcmp(p + 0xd35050, "\x56\x48\x83\xec\x20\xe8\x76\x22\x70\xff", 10) &&
                   !memcmp(p + 0x518cf60, "\x89\xc8\x25\x00\x00\x3e\x00\x3d\x00\x00\x04\x00", 12) &&
                   !memcmp(p + 0x24fb8c0, "\x41\x57\x41\x56\x56\x57\x55\x53\x48\x81\xec\xa8", 12) &&
                   !memcmp(p + 0x50718f9, "\x48\x8d\x3d\xd0\x5f\xb0\x05", 7) &&
                   !memcmp(p + 0x24fba10, "\x44\x0f\xb7\x8f\x18\x2f\x00\x00", 8) &&
                   !memcmp(p + 0x501bc50, "\x48\x85\xc9\x74\x0d\xf6\x81\x58\x01\x00\x00\x02", 12) &&
                   !memcmp(p + 0x24fbbe4, "\xf6\x86\xb0\x00\x00\x00\x01", 7)
               ? p
               : nullptr;
}
static Rig locate(Entity truck, unsigned char *p) {
    uint32_t parts[512]{};
    int n = getVehicleParts(truck, parts, 512);
    if (!p || n <= 0 || n > 512 || std::find(parts, parts + n, part) == parts + n)
        return {};
    using P = unsigned char *;
    alignas(16) Entity h = truck;
    P car = reinterpret_cast<P (*)(const Entity *)>(p + 0xd35050)(&h);
    uint32_t id{}, count{};
    if (!car || !PoseView::read(car + 0x9c, id) || (id & 0x3e0000) != 0x40000)
        return {};
    P list = reinterpret_cast<P (*)(uint32_t)>(p + 0x518cf60)(id);
    P entries{};
    if (!list || !PoseView::read(list + 0x24, count) || count > 32 || !PoseView::read(list + 0x28, entries) ||
        !entries)
        return {};
    for (uint32_t j = 0; j < count; ++j) {
        P arm{}, table{}, data{};
        if (PoseView::read(entries + 8 * j, arm) && arm && PoseView::read(arm, table) &&
            table == p + 0x61f7c90 && PoseView::read(arm + 0x20, data)) {
            Rig result{arm, car, data, id};
            if (result.valid(p + 0x61f7c90))
                return result;
        }
    }
    return {};
}

namespace pad = vise::natives::PAD;

// While seated the game owns the input, joint speeds and HUD. The standard
// D7700 only needs its existing upper-arm modifier enabled on this instance.
struct CabUpper {
    Entity truck{};
    Rig rig{};
    UpperSwitch upper{};
    float scan{};
    bool independent{};
    void clear() {
        Ptr p = upper.owned ? image() : nullptr;
        if (p && rig.valid(p+0x61f7c90))
            upper.restore(rig.arm[0xb0]);
        *this = {};
    }
    void tick(Entity driver, float dt) {
        if (driver != truck) {
            clear();
            truck = driver;
        }
        if (!truck.valid() || (!rig.arm && (scan -= dt) > 0))
            return;
        Ptr p = image();
        if (!p || !same(driver,D7700) || !parked(driver) || DLC::GET_IS_LOADING_SCREEN_ACTIVE() ||
            STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || CAM::IS_SCREEN_FADED_OUT() ||
            !(MISC::GET_FRAME_TIME() > 0)) {
            clear();
            truck = driver;
            scan = .20f;
            return;
        }
        if (!rig.arm) {
            rig = locate(driver,p);
            scan = .25f;
            if (!rig.arm)
                return;
        }
        if (!rig.valid(p+0x61f7c90))
            return clear();
        const bool first = !upper.owned;
        upper.enable(rig.arm[0xb0]);
        if (first && upper.owned)
            logLine("D7700 cab: native upper arm modifier enabled.");
        const bool single = rig.arm[0xb4] == 0;
        if (single != independent)
            logLine(single ? "D7700 cab: native upper arm selected." : "D7700 cab: coupled lift selected.");
        independent = single;
    }
} cabUpper;

static bool held(Hash key) {
    return game::invoke<float>(pad::GET_CONTROL_UNBOUND_NORMAL, 0, key) > .5f;
}

static void deviceFallback(Inputs &out) {
    if (auto lib = GetModuleHandleW(L"SDL3.dll")) {
        auto symbol = [lib](const char *s) { return reinterpret_cast<void *>(GetProcAddress(lib,s)); };
        auto list = reinterpret_cast<uint32_t *(*)(int *)>(symbol("SDL_GetGamepads"));
        auto find = reinterpret_cast<void *(*)(uint32_t)>(symbol("SDL_GetGamepadFromID"));
        auto button = reinterpret_cast<bool (*)(void *, int)>(symbol("SDL_GetGamepadButton"));
        auto axis = reinterpret_cast<short (*)(void *, int)>(symbol("SDL_GetGamepadAxis"));
        auto release = reinterpret_cast<void (*)(void *)>(symbol("SDL_free"));
        int count{};
        if (list && find && button && axis && release) {
            if (auto ids = list(&count)) {
                bool found{};
                for (int i=0; i<count; ++i) {
                    if (auto pad = find(ids[i])) {
                        found = true;
                        out.fallback(axis(pad,0)/32768.f,axis(pad,1)/32768.f,button(pad,2),button(pad,0));
                    }
                }
                release(ids);
                if (found)
                    return;
            }
        }
    }
    for (DWORD i=0; i<XUSER_MAX_COUNT; ++i) {
        XINPUT_STATE state{};
        if (XInputGetState(i,&state) == ERROR_SUCCESS) {
            const auto &p = state.Gamepad;
            out.fallback(p.sThumbLX/32768.f,-p.sThumbLY/32768.f,
                         p.wButtons & XINPUT_GAMEPAD_X,p.wButtons & XINPUT_GAMEPAD_A);
        }
    }
}

static bool seatedInputs(Ptr input, InputView &view, Inputs &out) {
    Ptr records{};
    uint32_t count{};
    uint8_t generation{}, tail{};
    if (!PoseView::read(input+0x300,count) || count < 5 || count > 4096 ||
        !PoseView::read(input+0x308,records) || !records ||
        !PoseView::read(input+0x2a45,generation) ||
        !PoseView::read(records+InputView::stride*count-1,tail) ||
        !sample(input,records,count,generation,out))
        return false;
    for (int i : {Turn, Lift, Upper, Brake}) {
        Hash key = i == Brake ? handbrake : bindings[i].control;
        out.accept(i,game::invoke<float>(pad::GET_CONTROL_UNBOUND_NORMAL,0,key));
    }
    if (out.physical[Turn] == 0x3010)
        out.accept(Turn,game::invoke<float>(pad::GET_CONTROL_UNBOUND_NORMAL,0,moveLR));
    if (out.physical[Lift] == 0x3011)
        out.accept(Lift,game::invoke<float>(pad::GET_CONTROL_UNBOUND_NORMAL,0,moveUD));
    deviceFallback(out);
    view.fill(out,generation);
    return true;
}

// The driver method assumes a live three-axis configuration. During streaming
// the vehicle can still exist after its settings have been detached.
static bool configured(Ptr base, const Rig &rig) {
    using Component = Ptr (*)(uint32_t);
    Ptr db = reinterpret_cast<Component>(base+0x4fe37f0)(rig.id);
    Ptr settings{}, values{}, groups{};
    uint32_t n{}, key{};
    if (!db || !PoseView::read(base+0x6dc9d60, settings) || !settings ||
        !PoseView::read(settings+0x68, key) || key != 0xaba6ff99 ||
        !PoseView::read(db+0x30, n) || !n || n > 64 ||
        !PoseView::read(db+0x28, values) || !values || !PoseView::read(db+0x38, groups) || !groups)
        return false;
    for (uint32_t i=0; i<n; ++i) {
        struct Group { uint8_t tags[16]; struct { uint32_t hash, index; } cells[16]; } group{};
        if (!PoseView::read(groups+144*i, group))
            return false;
        for (int k=0; k<16; ++k) {
            if ((group.tags[k] & 0x80) || group.cells[k].hash != key)
                continue;
            Ptr config{}, array{};
            uint16_t count{};
            if (group.cells[k].index >= n*16 || !PoseView::read(values+8*group.cells[k].index, config) ||
                !config || !PoseView::read(config+16, count) || count != 3 ||
                !PoseView::read(config+8, array) || !array)
                return false;
            constexpr Hash bones[]{0x4927197d, 0x78bd1491, 0x7f9275ab};
            for (int j=0; j<3; ++j) {
                Hash bone{};
                if (!PoseView::read(array+56*j+4, bone) || bone != bones[j])
                    return false;
            }
            return true;
        }
    }
    return false;
}

struct Trace {
    unsigned hudMask{}, mirrors{};
    float minLift{}, maxLift{};
    float peak[Channels]{}, speed[3]{};
    void observe(const Inputs &frame, const Rig &rig) {
        mirrors |= frame.mirrors;
        minLift = fminf(minLift,frame.value[Lift]);
        maxLift = fmaxf(maxLift,frame.value[Lift]);
        for (int i=0; i<Channels; ++i)
            if (fabsf(frame.value[i]) > fabsf(peak[i]))
                peak[i] = frame.value[i];
        for (int i=0; i<3; ++i) {
            float v{};
            if (PoseView::read(rig.joints+72*i+8,v) && fabsf(v) > fabsf(speed[i]))
                speed[i] = v;
        }
    }
    void print(const Rig &rig) {
        char msg[280];
        float angle[3]{}, target[3]{};
        for (int i=0; i<3; ++i) {
            PoseView::read(rig.joints+72*i+0x34,angle[i]);
            PoseView::read(rig.joints+72*i+0x38,target[i]);
        }
        snprintf(msg,sizeof msg,"D7700 basket: hud=%x axes=%x mode=%u lr=%.2f ud=[%.2f,%.2f] upper=%.0f brake=%.0f "
                 "speed=%.2f/%.2f/%.2f angles=%.1f/%.1f/%.1f targets=%.1f/%.1f/%.1f",
                 hudMask,mirrors,unsigned(rig.arm[0xb4]),peak[Turn],minLift,maxLift,peak[Upper],peak[Brake],
                 speed[0],speed[1],speed[2],angle[0]/rad,angle[1]/rad,angle[2]/rad,
                 target[0]/rad,target[1]/rad,target[2]/rad);
        logLine(msg);
        *this = {};
    }
};

static bool dispatch(Ptr base, const Rig &rig, Entity truck, DriverHud &controls, Trace &trace) {
    Ptr fn{}, input = base+0xab778d0;
    InputView view{};
    Inputs frame{};
    if (!PoseView::read(base+0x61f7cc0, fn) || fn != base+0x24fb8c0 ||
        !configured(base, rig))
        return false;
    // Enable the game's arm actions for this frame only, while the player is on foot.
    game::invoke<int>(pad::_ADD_CONTROL_REQUEST_THIS_FRAME, 0x605dc1dfu, 0);
    game::invoke<int>(pad::_ADD_CONTROL_REQUEST_THIS_FRAME, 0x0b18ac88u, 0);
    for (Hash key : {bindings[Turn].control,bindings[Lift].control,bindings[Upper].control,handbrake})
        game::invoke<void>(pad::ENABLE_CONTROL_ACTION,0,key,true);
    if (!seatedInputs(input,view,frame))
        return false;
    const bool brake = frame.value[Brake] > .5f;
    trace.hudMask = controls.update(frame.value[Upper] > 0,brake);
    if (fabsf(frame.value[Lift]) >= .5f || (brake && fabsf(frame.value[Turn]) >= .5f))
        game::invoke<void>(vise::natives::PHYSICS::ACTIVATE_PHYSICS,truck);
    using Component = Ptr (*)(uint32_t);
    Ptr gate = reinterpret_cast<Component>(base+0x50572a0)(rig.id), owner{};
    if (!rig.valid(base+0x61f7c90) ||
        (gate && (!PoseView::read(gate+8,owner) || owner != rig.vehicle)))
        return false;
    // Only expose the upper-arm modifier and rotation gate during this call.
    // The engine reads its own action handles, dead zone and joint settings.
    UpperSwitch upper{};
    const auto savedTurn = rig.arm[0x72];
    // With no occupant the vehicle can clear its driver-input bit. Grant
    // it only for this component's synchronous dispatch, never a vehicle tick.
    const bool grant = gate && !(gate[16]&4);
    if (grant)
        gate[16] |= 4;
    upper.enable(rig.arm[0xb0]);
    rig.arm[0x72] = brake;
    reinterpret_cast<void (*)(Ptr, Ptr)>(fn)(rig.arm, view.bytes);
    if (grant)
        gate[16] &= ~4u;
    rig.arm[0x72] = savedTurn;
    upper.restore(rig.arm[0xb0]);
    trace.observe(frame,rig);
    return true;
}

static void suppressPed() {
    // Frame-scoped exclusions leave the camera, pause and standalone action available.
    for (auto name : {"INPUT_MOVE_LR","INPUT_MOVE_UD","INPUT_MOVE_UP_ONLY","INPUT_MOVE_DOWN_ONLY",
                      "INPUT_MOVE_LEFT_ONLY","INPUT_MOVE_RIGHT_ONLY","INPUT_SPRINT","INPUT_JUMP",
                      "INPUT_DUCK","INPUT_COVER","INPUT_ATTACK","INPUT_ATTACK2","INPUT_AIM",
                      "INPUT_RELOAD","INPUT_MELEE_ATTACK_LIGHT","INPUT_MELEE_ATTACK_HEAVY",
                      "INPUT_MELEE_BLOCK","INPUT_SELECT_WEAPON","INPUT_WEAPON_WHEEL_UD",
                      "INPUT_WEAPON_WHEEL_LR","INPUT_PICKUP","INPUT_CONTEXT","INPUT_PHONE"})
        PAD::DISABLE_CONTROL_ACTION(0, labelHash(name,true), true);
}

static bool readPin(const Rig &rig, Entity truck, Pose &pin, int *boneIndex = nullptr) {
    PoseView view{};
    int bone{};
    if (!view.bind(truck) || view.vehicle != rig.vehicle ||
        !PoseView::read(rig.joints+3*72+4, bone))
        return false;
    const int slot = view.slot(bone);
    if (slot < 0 || !PoseView::read(view.modelPose(slot),pin))
        return false;
    const auto q = pin.q;
    if (!(fabsf(q.x*q.x+q.y*q.y+q.z*q.z+q._w*q._w-1) < .01f &&
          fabsf(pin.p.x)<16 && fabsf(pin.p.y)<20 && fabsf(pin.p.z)<18))
        return false;
    if (boneIndex)
        *boneIndex = bone;
    return true;
}

// Read the two live transforms in the same coordinate frame. While a ped is
// sprawled, the script origin can be different from the body on the deck.
static V bodyInBasket(Ptr base, const Rig &rig, const Pose &pin, Entity truck, Ped ped) {
    Ptr body{};
    V root{}, basis[4]{};
    if (PoseView::read(base+0xab56e38,body) && body && PoseView::read(body+0x70,root) &&
        PoseView::read(rig.vehicle+0x40,basis)) {
        const auto project = [&](V axis) {
            return (root.x-basis[3].x)*axis.x + (root.y-basis[3].y)*axis.y + (root.z-basis[3].z)*axis.z;
        };
        V local = localPoint(pin,{project(basis[0]),project(basis[1]),project(basis[2])});
        if (inside(local))
            return local;
    }
    return localPoint(pin,relative(truck,ped));
}

static Hit probeVehicle(V at, float above, float below, Entity ignore) {
    V a = at, b = at;
    a.z += above;
    b.z -= below;
    const int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(a, b, 2, ignore, 7);
    alignas(16) V hitAt{}, normal{};
    alignas(16) Entity hit{};
    alignas(16) int touched[4]{};
    if (ray && SHAPETEST::GET_SHAPE_TEST_RESULT(ray, (Any)touched, (Any)&hitAt, (Any)&normal,
                                               (Any)&hit, false) == 2 &&
        touched[0] && hitAt.z >= b.z && hitAt.z <= a.z)
        return {hitAt.z, false, hit};
    return {NAN, false, {}};
}

static Entity findBasket(Ped ped, Ptr base, Rig &rig, bool player) {
    const Entity last = PLAYER::GET_PLAYERS_LAST_VEHICLE();
    const auto check = [&](Entity h) {
        if (!same(h,D7700))
            return false;
        const auto candidate = locate(h,base);
        Pose pin{};
        if (!candidate.arm || !readPin(candidate,h,pin))
            return false;
        const V pos = player ? bodyInBasket(base,candidate,pin,h,ped)
                             : localPoint(pin,relative(h,ped));
        if (!inside(pos) || (!player && pos.z < -.46f))
            return false;
        rig = candidate;
        return true;
    };
    if (check(last))
        return last;
    const V position = point(ped);
    const auto under = probeVehicle(position,.12f,1.50f,ped);
    if (under.entity != last && check(under.entity))
        return under.entity;
    const auto closest = game::invoke<Entity>(vise::natives::VEHICLE::GET_CLOSEST_VEHICLE,
                                               position,19.f,D7700,70);
    if (closest != last && closest != under.entity && check(closest))
        return closest;
    return {};
}

struct PartnerStation {
    Ped partner{};
    Entity truck{};
    Rig rig{};
    uint64_t scanAt{}, renewAt{};

    void release() {
        // Let our short task expire. The manual PartnerWait command may
        // independently own a task of the same type.
        if (truck.valid())
            logLine("D7700 basket: partner stand-still released.");
        truck = {};
        rig = {};
        renewAt = 0;
    }

    void tick(uint64_t now) {
        if (now < scanAt)
            return;
        scanAt = now + 150;
        auto base = image();
        namespace n = vise::natives;
        if (!base || DLC::GET_IS_LOADING_SCREEN_ACTIVE() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
            CAM::IS_SCREEN_FADED_OUT() || !game::invoke<bool>(n::PLAYER::_IS_SWITCH_PARTNER_ACTIVE))
            return release();
        const Ped ped = game::invoke<Ped>(n::PLAYER::_GET_PARTNER_PED);
        if (ped != partner) {
            release();
            partner = ped;
        }
        if (!alive(ped) || ped == PLAYER::PLAYER_PED_ID() || IS_ENTITY_DEAD(ped) ||
            !PED::IS_PED_ON_FOOT(ped) || PED::IS_PED_RAGDOLL(ped) ||
            PED::IS_PED_FALLING(ped) || PED::IS_PED_CLIMBING(ped))
            return release();

        if (truck.valid()) {
            Pose pin{};
            if (!same(truck,D7700) || !rig.valid(base+0x61f7c90) || !readPin(rig,truck,pin)) {
                release();
            } else {
                const V pos = localPoint(pin,relative(truck,ped));
                if (!inside(pos) || pos.z < -.46f)
                    release();
            }
        }
        if (!truck.valid()) {
            truck = findBasket(ped,base,rig,false);
            if (!truck.valid())
                return;
            logLine("D7700 basket: partner stand-still engaged.");
        }
        if (now >= renewAt || !TASK::IS_PED_STILL(ped)) {
            TASK::TASK_STAND_STILL(ped,650);
            renewAt = now + 400;
        }
    }
} partnerStation;

struct Station {
    Entity truck{}, ped{};
    Rig rig{};
    Switch mode{};
    Interaction prompt{};
    Trace trace{};
    DriverHud controls{};
    Recovery recovery{};
    float scan{}, report{};
    bool drove{};

    void stop() {
        controls.hide();
        auto base = image();
        if (drove && base && rig.valid(base+0x61f7c90)) {
            if (trace.hudMask || report < 1.95f)
                trace.print(rig);
            // Match the driver's neutral frame. Leave the automatic bucket
            // leveller alone. This also works during host detachment.
            for (int j=0; j<3; ++j) {
                auto joint = rig.joints+72*j;
                float angle{}, zero{};
                if (PoseView::read(joint+0x34,angle) && isfinite(angle)) {
                    memWrite(joint+8,&zero,sizeof zero);
                    memWrite(joint+0x38,&angle,sizeof angle);
                }
            }
        }
        drove = false;
        trace = {};
        report = 0;
    }
    void reset() {
        stop();
        prompt.hide();
        if (mode.active)
            logLine("D7700 basket: driver controls released.");
        *this = {};
        scan = .16f;
    }
    bool available(Entity h) const {
        return same(h,D7700) && parked(h) && !IS_ENTITY_DEAD(h) &&
               !alive(VEHICLE::GET_DRIVER_OF_VEHICLE(h));
    }
    void tick(float dt, uint64_t now) {
        if (!truck.valid() && (scan -= dt) > 0)
            return;
        auto base = image();
        Ped player = PLAYER::PLAYER_PED_ID();
        if (!base || !alive(player) || IS_ENTITY_DEAD(player) || DLC::GET_IS_LOADING_SCREEN_ACTIVE() ||
            STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())
            return reset();
        if (!truck.valid()) {
            truck = findBasket(player,base,rig,true);
            if (!truck.valid())
                return reset();
            ped = player;
        }
        Pose pin{};
        int bone{};
        if (ped != player || !same(truck,D7700) || !rig.valid(base+0x61f7c90) || !readPin(rig,truck,pin,&bone))
            return reset();
        V pos = bodyInBasket(base,rig,pin,truck,ped);
        if (!inside(pos))
            return reset();

        // Rescue is independent of the driver, parking threshold, focus, menu,
        // interaction, standing ray and the on-foot vehicle task.
        namespace n = vise::natives;
        const bool ragdoll = PED::IS_PED_RAGDOLL(ped);
        const bool fallen = ragdoll || PED::IS_PED_FALLING(ped) ||
            game::invoke<bool>(n::PED::IS_PED_FALLING_OVER,ped) ||
            game::invoke<bool>(n::PED::_IS_PED_LYING_DOWN,ped) ||
            game::invoke<bool>(n::TASK::IS_PED_GETTING_UP,ped);
        const bool stuck = recovery.down(pos,fallen);
        if (stuck && !recovery.deadline)
            logLine("D7700 basket: body on deck, 5s recovery timer started.");
        const bool recover = recovery.due(stuck,now);
        if (stuck) {
            if (drove)
                stop();
            if (prompt.id || prompt.fallback.id || prompt.elapsed)
                prompt.hide();
            mode = {};
            if (recover) {
                V floor = GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(truck,floorCentre(pin));
                if (!isfinite(floor.x) || !isfinite(floor.y) || !isfinite(floor.z))
                    return reset();
                // Stock baskets end before the widened centre. Use the stock
                // floor when confirmed, but never wait on a missing ray hit.
                if (pos.y > -.72f && probeVehicle(floor,.18f,.18f,ped).entity != truck) {
                    V stock = GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS(truck,floorCentre(pin,-.36f));
                    if (probeVehicle(stock,.18f,.18f,ped).entity == truck)
                        floor = stock;
                }
                standPlayer(ped,floor,ragdoll);
                logLine("D7700 basket: forced upright at basket centre.");
                mode.release = true;
            }
            return;
        }
        if (!gameInView() || !available(truck) || CAM::IS_SCREEN_FADED_OUT() ||
            MISC::GET_FRAME_TIME() <= 0 || alive(PED::GET_VEHICLE_PED_IS_USING(player,false)) ||
            PED::IS_PED_SWIMMING(player) || PED::IS_PED_CLIMBING(player))
            return reset();
        // The live basket bounds already identify the station. A ray from the
        // ped can miss the raised deck or hit a rail and must not gate entry.
        const bool down = held(use) || held(EnterVehicle);
        const bool tap = (mode.active && (down || controls.tapped())) || PAD::IS_CONTROL_JUST_PRESSED(0,use) ||
                         PAD::IS_CONTROL_JUST_PRESSED(0,EnterVehicle);
        PAD::DISABLE_CONTROL_ACTION(0,EnterVehicle,false);
        bool completed{};
        if (!mode.active && !mode.release) {
            const V anchor = game::invoke<V>(n::ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE,truck,bone);
            V offset = GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS(truck,anchor);
            const V delta{offset.x-pin.p.x,offset.y-pin.p.y,offset.z-pin.p.z};
            if (!(delta.x*delta.x+delta.y*delta.y+delta.z*delta.z < .25f*.25f))
                offset = pin.p;
            offset.z += .12f;
            if (!isfinite(offset.x) || !isfinite(offset.y) || !isfinite(offset.z))
                return reset();
            const int previous = prompt.id, previousHud = prompt.fallback.id;
            completed = prompt.poll(truck,offset,down,dt);
            if (prompt.id != previous || prompt.fallback.id != previousHud) {
                char msg[216];
                snprintf(msg,sizeof msg,"D7700 basket: hinge bone=%d world action=%d HUD fallback=%d offset=%.2f/%.2f/%.2f local ped=%.2f/%.2f/%.2f",
                         bone,prompt.id,prompt.fallback.id,offset.x,offset.y,offset.z,pos.x,pos.y,pos.z);
                logLine(msg);
            }
        }
        if (mode.update(down,completed,tap)) {
            prompt.hide();
            logLine(mode.active ? "D7700 basket: driver controls engaged." :
                                  "D7700 basket: driver controls released.");
            if (!mode.active) {
                stop();
                return;
            }
        }
        if (!mode.active)
            return;
        if (!dispatch(base,rig,truck,controls,trace)) {
            logLine("D7700 basket: driver context unavailable, cancelling.");
            return reset();
        }
        drove = true;
        suppressPed();
        if ((report -= dt) <= 0) {
            report = 2;
            trace.print(rig);
        }
    }
} station;
#endif
} // namespace basket
