// The activity filter and its selectable rows are separate. The VISE 0.8
// map_row_add API can only nest under a custom tab. Extend the stock bound
// list with one standalone activity using the title's VM allocation APIs.
// Layout references: VISE core/map_rows.hpp, map_rows.cpp and game_ui.cpp.
namespace activityIndex {
using Ptr = uintptr_t;
constexpr Hash activities = 0x573A3700, entryType = 0x3529322B, markerTemplate = 0xF88D8992;
constexpr unsigned limit = 96;
constexpr Hash bindingName = 0x2E7CBED6, sourceType = 0x057EC478;
enum class Lookup { Registry, Binding, Owner, Handle, Source, Linked };

// A handle is relative to its script VM. Only accept the registered source
// whose strip owns the exact item source currently being reset.
template<class VM>
Ptr resolve(VM &vm, Ptr registry, Ptr heap, unsigned owner, Ptr items, Lookup &stage) {
    stage = Lookup::Registry;
    const auto groups = vm.word(registry);
    const Ptr table = vm.ptr(registry + 8);
    if (!table || !groups || groups > 4096 || (groups & (groups - 1)))
        return 0;
    unsigned hash = bindingName;
    hash = (hash ^ (hash >> 16)) * 0x85EBCA6Bu;
    hash = (hash ^ (hash >> 13)) * 0xC2B2AE35u;
    hash ^= hash >> 16;
    stage = Lookup::Binding;
    for (unsigned n = 0; n < groups; ++n) {
        const unsigned index = ((hash >> 7) + n) & (groups - 1);
        const Ptr group = table + index * 0x190;
        unsigned char controls[16];
        if (!vm.read(group, controls))
            return 0;
        bool empty = false;
        for (unsigned i = 0; i < 16; ++i) {
            empty |= controls[i] == 0x80;
            const Ptr cell = group + 16 + i * 24;
            if (controls[i] != (hash & 127) || vm.word(cell) != bindingName)
                continue;
            const Ptr obj = vm.ptr(cell + 8);
            if (!obj || vm.word(obj + 0x4C8) != sourceType)
                return 0;
            stage = Lookup::Owner;
            if (!heap || !owner || vm.word(obj + 0x4C4) != owner)
                return 0;
            stage = Lookup::Handle;
            const auto handle = vm.word(obj + 0x4C0);
            const unsigned slot = (handle >> 4) & 65535;
            const auto stride = vm.word(heap + 0x161C);
            const Ptr slots = vm.ptr(heap + 0x1610);
            if ((handle & 0x8000000f) != 0x80000002 || !slots || slot >= vm.word(heap + 0x1618) ||
                stride < 8 || stride > 4096)
                return 0;
            const Ptr source = vm.ptr(slots + Ptr(slot) * stride) & 0x00ffffffffffffffull;
            stage = Lookup::Source;
            if (!source || vm.kind(source) != sourceType)
                return 0;
            const Ptr strip = vm.ptr(source + 0x28);
            if (!strip || vm.ptr(strip + 8) != items || vm.ptr(vm.ptr(strip + 0x28) + 0x28) != source)
                return 0;
            stage = Lookup::Linked;
            return source;
        }
        if (empty)
            break;
    }
    return 0;
}
struct Row {
    Ptr klass;
    Hash key, layout, text;
    uint32_t reserved[3];
    int blip, destination;
    uint32_t tail[2];
};
static_assert(sizeof(Row) == 48 && offsetof(Row, blip) == 0x20);
// The strip is a recycled window. Its manager caches rows on demand. Only
// edit a fully populated, dense sequence, never the recycled strip itself.
constexpr Hash wrapperType = 0x3300F2B0;
struct Entry {
    unsigned hash, next, key, padding;
    Ptr wrapper;
};
static_assert(sizeof(Entry) == 24);
struct Snapshot {
    Ptr source{}, items{}, list{}, queue{}, map{}, order{}, buckets{}, entries{};
    Ptr rowClass{}, wrapperClass{};
    unsigned count{}, slot{}, headings{}, queueVersion{}, mapVersion{}, capacity{}, orderCapacity{};
    Ptr wrappers[limit]{};
    int existing{};
    bool owned{};
    Ptr entry(unsigned i) const { return entries + 0x28 + sizeof(Entry) * i; }
    Ptr ref(unsigned i) const { return entry(i) + 0x10; }
};
static Ptr indexAt(Ptr array, unsigned i) { return array + 0x28 + 4 * i; }

// The title stays "Activities" inside races. The navigation stack under
// the manager contains the group key (e.g. 35A03F08) at depth one.
template<class VM>
bool atRoot(VM &vm, Ptr manager) {
    const Ptr path = vm.ptr(manager + 0x30);
    return vm.kind(manager) == 0xE8802125 && vm.kind(path) == 0xCED72472 &&
           vm.word(path + 16) == 0;
}

template<class VM>
bool inspect(VM &vm, int wanted, Snapshot &s) {
    s = {};
    s.source = vm.source();
    if (!s.source || vm.kind(s.source) != sourceType || vm.word(s.source + 0x18) != activities)
        return false;
    const Ptr strip = vm.ptr(s.source + 0x28);
    const Ptr manager = vm.ptr(s.source + 0x10);
    if (vm.kind(strip) != 0x06B581AC || vm.ptr(strip + 0x18) != manager || !atRoot(vm, manager))
        return false;
    s.items = vm.ptr(strip + 8);
    s.list = vm.ptr(strip + 0x10);
    s.queue = vm.ptr(manager + 0x20);
    s.map = vm.ptr(manager + 0x28);
    if (vm.kind(s.items) != 0x4EAF4AFE || vm.word(s.items + 0x120) != bindingName ||
        vm.kind(s.list) != 0x937D990F || vm.kind(s.queue) != 0xCC69351E || vm.kind(s.map) != 0x3B920CF0)
        return false;
    s.order = vm.ptr(s.queue + 8);
    s.buckets = vm.ptr(s.map + 8);
    s.entries = vm.ptr(s.map + 16);
    s.count = vm.word(s.map + 24);
    s.queueVersion = vm.word(s.queue + 28);
    s.mapVersion = vm.word(s.map + 28);
    s.capacity = vm.word(s.entries + 8);
    s.orderCapacity = vm.word(s.order + 8);
    if (!s.count || s.count >= limit || s.count > s.capacity || s.count > s.orderCapacity ||
        vm.word(s.queue + 16) || vm.word(s.queue + 20) != s.count % s.orderCapacity ||
        vm.word(s.queue + 24) != s.count || vm.ptr(s.map + 32) != 0xffffffffull ||
        vm.kind(s.entries) != 0xE4BF15E8 || vm.ptr(s.entries + 16) != sizeof(Entry) ||
        vm.kind(s.order) != 0xE4BF15E8 || vm.ptr(s.order + 16) != 4 ||
        vm.kind(s.buckets) != 0xE4BF15E8 || vm.ptr(s.buckets + 16) != 4 ||
        vm.word(s.buckets + 8) != s.capacity)
        return false;
    s.slot = s.count;
    for (unsigned i = 0; i < s.count; ++i) {
        Entry e{};
        if (!vm.read(s.entry(i), e) || e.key != i || e.hash != i || e.next != ~0u ||
            vm.word(indexAt(s.order, i)) != i || vm.word(indexAt(s.buckets, i)) != i ||
            vm.kind(e.wrapper) != wrapperType)
            return false;
        s.wrappers[i] = e.wrapper;
        const Ptr obj = vm.ptr(e.wrapper + 8);
        const auto kind = vm.kind(obj);
        if (vm.word(obj + 12) != vm.word(e.wrapper + 16))
            return false;
        if (kind == 0x30E31F2D)
            return false; // Nested heading, even while the navigation stack is changing.
        if (kind == 0x92918902) {
            ++s.headings;
            if (s.slot == s.count)
                s.slot = i;
            continue;
        }
        if (kind != entryType && kind != 0xF22A9866)
            return false;
        Row row{};
        if (!vm.read(obj, row))
            return false;
        if (kind == entryType && row.layout == markerTemplate) {
            s.rowClass = row.klass;
            s.wrapperClass = vm.ptr(e.wrapper);
            if ((vm.word(row.klass + 0x70) & 65535) != 40 ||
                (vm.word(s.wrapperClass + 0x70) & 65535) != 16)
                return false;
        }
        const bool own = kind == entryType && row.key == dispatchTitle && row.layout == markerTemplate;
        if (own || (wanted && row.blip == wanted)) {
            if (s.existing || !row.blip) return false;
            s.existing = row.blip;
            s.owned = own;
            s.slot = i;
        }
    }
    return s.rowClass != 0 && s.headings != 0;
}

template<class VM>
Hash descriptor(VM &vm, const Snapshot &s, int wanted) {
    if (!wanted || !s.owned || s.existing != wanted || s.slot >= s.count)
        return 0;
    const Ptr row = vm.ptr(s.wrappers[s.slot] + 8);
    const Ptr rendered = vm.ptr(s.items + 0x118);
    const Ptr array = vm.ptr(s.list + 8);
    const unsigned visible = vm.word(s.items + 0x114);
    if (!rendered || !visible || visible > s.count || visible != vm.word(s.list + 16) ||
        vm.word(array + 8) < visible || vm.word(row + 0x24) != unsigned(wanted) ||
        vm.word(row + 0x10) != dispatchTitle)
        return 0;
    for (unsigned i = 0; i < visible; ++i)
        if (vm.ptr(array + 40 + 8 * i) == row)
            return vm.word(rendered + 0x30 * i + 0x20);
    return 0; // The user may have scrolled past the VT row.
}

enum class Change { None, Added, Removed, Failed };
template<class VM>
Change sync(VM &vm, int wanted, Snapshot &s, unsigned &total, int &focus) {
    if (s.existing == wanted || (s.existing && !s.owned))
        return Change::None;
    const unsigned n = s.count, slot = s.slot;
    const bool add = wanted && !s.owned;
    const unsigned next = !wanted ? n - 1 : n + unsigned(add);
    if (!next || next >= limit || (wanted && (n >= s.capacity || n >= s.orderCapacity ||
        vm.word(indexAt(s.buckets, n)) != ~0u || vm.ptr(s.ref(n)))))
        return Change::Failed;

    // Use the unused dictionary cell to root the new wrapper during the
    // second allocation. No live key points to it until both objects exist.
    Ptr wrapper{};
    if (wanted) {
        const auto current = [&] {
            Snapshot fresh;
            if (!inspect(vm, wanted, fresh) || fresh.count != n || fresh.slot != slot ||
                fresh.mapVersion != s.mapVersion || fresh.queueVersion != s.queueVersion ||
                fresh.existing != s.existing || fresh.capacity <= n || fresh.orderCapacity <= n)
                return false;
            s = fresh;
            return true;
        };
        wrapper = vm.makeRow(s.wrapperClass);
        if (!wrapper || !current() || vm.ptr(wrapper) != s.wrapperClass ||
            vm.ptr(s.ref(n)) || !vm.install(s.ref(n), wrapper))
            return Change::Failed;
        const Ptr row = vm.makeRow(s.rowClass);
        if (!current()) {
            if (vm.source() == s.source && vm.ptr(s.map + 16) == s.entries &&
                vm.word(s.map + 24) == n && vm.ptr(s.ref(n)) == wrapper)
                vm.install(s.ref(n), 0);
            return Change::Failed;
        }
        wrapper = vm.ptr(s.ref(n));
        Row record{s.rowClass, dispatchTitle, markerTemplate, dispatchTitle, {}, wanted, wanted, {}};
        if (!row || vm.ptr(row) != s.rowClass || vm.ptr(wrapper) != s.wrapperClass ||
            !vm.write(row + 8, &record.key, sizeof record - 8) ||
            !vm.install(wrapper + 8, row) || !vm.write(wrapper + 16, &markerTemplate, 4)) {
            vm.install(s.ref(n), 0);
            return Change::Failed;
        }
    }

    // No allocating calls while publishing. Keep sequential integer keys
    // and move just the references. Leave every original row untouched.
    const unsigned tail = add ? n : n - 1;
    const auto put = [&](Ptr addr, unsigned v) { return vm.write(addr, &v, sizeof v); };
    const auto size = [&](unsigned count, unsigned delta) {
        const unsigned q[] = {count % s.orderCapacity, count, s.queueVersion + delta};
        const unsigned d[] = {count, s.mapVersion + delta};
        return vm.write(s.queue + 20, q, sizeof q) && vm.write(s.map + 24, d, sizeof d);
    };
    const auto tailKey = [&](bool live) {
        const unsigned key[] = {live ? tail : 0, live ? ~0u : 0, live ? tail : 0, 0};
        return vm.write(s.entry(tail), key, sizeof key) && put(indexAt(s.buckets, tail), live ? tail : ~0u) &&
               put(indexAt(s.order, tail), live ? tail : 0);
    };
    const auto rollback = [&] {
        for (unsigned i = slot; i < n; ++i)
            vm.install(s.ref(i), s.wrappers[i]);
        if (wanted) vm.install(s.ref(n), 0);
        if (n != next) tailKey(!add);
        size(n, 0);
        return Change::Failed;
    };
    if (add) {
        for (unsigned i = n; i > slot; --i)
            if (!vm.install(s.ref(i), s.wrappers[i - 1])) return rollback();
    } else if (!wanted) {
        for (unsigned i = slot; i + 1 < n; ++i)
            if (!vm.install(s.ref(i), s.wrappers[i + 1])) return rollback();
        if (!vm.install(s.ref(tail), 0)) return rollback();
    }
    if (wanted && (!vm.install(s.ref(slot), wrapper) || (!add && !vm.install(s.ref(n), 0))))
        return rollback();
    if ((n != next && !tailKey(add)) || !size(next, 1))
        return rollback();
    Snapshot check;
    if (!inspect(vm, wanted, check) || check.count != next || check.existing != wanted ||
        (wanted && (!check.owned || check.slot != slot)))
        return rollback();
    if (focus >= int(slot) && focus < int(n)) {
        if (add) ++focus;
        else if (!wanted && (focus > int(slot) || focus == int(next))) --focus;
    }
    total = next;
    s = check;
    return wanted ? Change::Added : Change::Removed;
}

struct Refresh {
    const char *status{};
    unsigned loaded{}, total{}, slot{limit};
    Hash layout{};
};

// On 1.0.2.1 focus mode -3 asks the native renderer for the last window.
// On a long list, complete the cache before inserting and restore focus
// within this same callback, including when the second read fails.
template<class VM, class Reset, class Notify>
Refresh refresh(VM &vm, int wanted, unsigned count, int focus, Reset reset, Notify notify) {
    reset(count, focus);
    Refresh out;
    const Ptr src = vm.source();
    if (!src) {
        out.status = "source unavailable";
        return out;
    }
    if (vm.word(src + 0x18) != activities)
        return out;
    if (!atRoot(vm, vm.ptr(src + 0x10))) {
        out.status = "nested list skipped";
        out.loaded = out.total = count;
        return out;
    }
    Snapshot s;
    bool ready = inspect(vm, wanted, s);
    const unsigned window = ready ? vm.word(s.items + 0x114) : 0;
    const bool needTail = ready && wanted && s.count == window && window < count &&
                          count <= 2 * window && vm.word(s.items + 0x128) == 0 &&
                          vm.word(s.items + 0x138) == count;
    if (needTail) {
        reset(count, -3);
        ready = inspect(vm, wanted, s);
    }
    out.loaded = out.total = s.count;
    if (!ready || (s.count != count && !(s.owned && s.count == count + 1))) {
        if (needTail) reset(count, focus);
        out.status = "layout mismatch after fill";
        return out;
    }
    const unsigned oldChoices = s.count - s.headings;
    const auto result = sync(vm, wanted, s, out.total, focus);
    if (result == Change::Failed) {
        if (needTail) reset(count, focus);
        out.status = "model update failed";
        return out;
    }
    if (needTail || result != Change::None || out.total != count)
        reset(out.total, focus);
    Snapshot check;
    if (!inspect(vm, wanted, check) || check.count != out.total || check.existing != wanted) {
        out.status = "model changed on rebind";
        out.total = check.count;
        return out;
    }
    out.slot = check.slot;
    out.layout = descriptor(vm, check, wanted);
    out.status = result == Change::Removed ? "removed" : !wanted ? "no offer" :
                 out.layout == markerTemplate ? "VT bound" : "VT present, check binding";
    const unsigned choices = check.count - check.headings;
    if (choices != oldChoices && vm.word(check.source + 0x38) == oldChoices &&
        vm.write(check.source + 0x38, &choices, sizeof choices))
        notify(check.source + 0x38);
    return out;
}
} // namespace activityIndex
