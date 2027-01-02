// The activity filter and its selectable rows are separate. The VISE 0.8
// map_row_add API can only nest under a custom tab. Extend the stock bound
// list with a transport section using the title's VM allocation APIs.
// Layout references: VISE core/map_rows.hpp, map_rows.cpp and game_ui.cpp.
namespace activityIndex {
using Ptr = uintptr_t;
constexpr Hash activities = 0x573A3700, entryType = 0x3529322B, markerTemplate = 0xF88D8992;
constexpr unsigned limit = 96;
constexpr Hash bindingName = 0x2E7CBED6, sourceType = 0x057EC478;
enum class Lookup { Registry, Binding, Owner, Handle, Source, Linked };

// Shared by the pause list and phone. Caller owns the UI lock.
template<class VM>
Ptr registeredBinding(VM &vm, Ptr registry, Hash name, Hash type, Lookup &stage) {
    stage = Lookup::Registry;
    const auto groups = vm.word(registry);
    const Ptr table = vm.ptr(registry + 8);
    if (!table || !groups || groups > 4096 || (groups & (groups - 1)))
        return 0;
    unsigned hash = name;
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
            if (controls[i] != (hash & 127) || vm.word(cell) != name)
                continue;
            const Ptr obj = vm.ptr(cell + 8);
            if (!obj || vm.word(obj + 0x4C8) != type)
                return 0;
            return obj;
        }
        if (empty)
            break;
    }
    return 0;
}
// A handle is relative to its script VM. Only accept the registered source
// whose strip owns the exact item source currently being reset.
template<class VM>
Ptr resolve(VM &vm, Ptr registry, Ptr heap, unsigned owner, Ptr items, Lookup &stage) {
    const Ptr obj = registeredBinding(vm, registry, bindingName, sourceType, stage);
    if (!obj) return 0;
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
// Tab definitions are value records, separate from the recycled wrappers.
// Rows of type 7 are single markers. Their actual blips live in the entry.
constexpr Hash sectionTitle = 0x8e6d10b3u, headingLayout = 0x7A5C560Du;
struct Definition {
    unsigned key, text, type, group, flags;
    bool vt(Hash title = dispatchTitle) const {
        return key == title && !group && !flags &&
               (key == sectionTitle ? text == key && type == 1 : !text && type == 7);
    }
};
static_assert(sizeof(Definition) == 20);
struct Tab {
    Hash title{dispatchTitle};
    Ptr definitions{}, data{};
    unsigned rows{}, version{}, recordCapacity{};
    bool hasVT{};
    Ptr at(unsigned i) const { return data + 40 + sizeof(Definition) * i; }
};
template<class VM>
bool activityTab(VM &vm, Ptr manager, Tab &tab) {
    const Ptr state = vm.ptr(manager + 8);
    const Ptr keys = vm.ptr(state + 24), tabs = vm.ptr(state + 32);
    const unsigned index = vm.word(manager + 64);
    if (vm.kind(state) != 0xF9CD4DDF || vm.kind(keys) != 0xE4BF15E8 || vm.kind(tabs) != 0xE4BF15E8 ||
        index >= vm.word(keys + 8) || index >= vm.word(tabs + 8) || index >= 64 ||
        vm.word(keys + 40 + index * 4) != activities)
        return false;
    const Ptr category = vm.ptr(tabs + 40 + index * 8);
    if (vm.kind(category) != 0x94706673 || vm.word(category + 24) != activities)
        return false;
    tab.definitions = vm.ptr(category + 40);
    tab.data = vm.ptr(tab.definitions + 8);
    tab.rows = vm.word(tab.definitions + 16);
    tab.version = vm.word(tab.definitions + 20);
    tab.recordCapacity = vm.word(tab.data + 8);
    if (vm.kind(tab.definitions) != 0xB9AC33BA || vm.kind(tab.data) != 0xE4BF15E8 ||
        vm.ptr(tab.data + 16) != sizeof(Definition) || !tab.rows || tab.rows > tab.recordCapacity ||
        tab.rows >= limit)
        return false;
    Definition last{};
    if (!vm.read(tab.at(tab.rows - 1), last)) return false;
    tab.hasVT = last.vt(tab.title);
    return true;
}
template<class VM>
bool publishTab(VM &vm, const Tab &tab, unsigned rows) {
    if (tab.rows == rows) return true;
    if (rows > tab.recordCapacity || (tab.hasVT ? rows + 1 != tab.rows : tab.rows + 1 != rows))
        return false;
    const Ptr field = tab.at(tab.hasVT ? rows : tab.rows);
    Definition before{};
    if (!vm.read(field, before) || (tab.hasVT && !before.vt(tab.title))) return false;
    const Definition record = tab.hasVT ? Definition{} : tab.title == sectionTitle ?
        Definition{tab.title, tab.title, 1, 0, 0} : Definition{tab.title, 0, 7, 0, 0};
    const unsigned header[] = {rows, tab.version + 1};
    if (!vm.write(field, &record, sizeof record)) return false;
    if (vm.write(tab.definitions + 16, header, sizeof header)) return true;
    vm.write(field, &before, sizeof before);
    return false;
}
struct Snapshot : Tab {
    Ptr source{}, items{}, list{}, queue{}, map{}, order{}, buckets{}, entries{};
    Ptr rowClass{}, wrapperClass{}, headingClass{};
    unsigned choices{};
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
bool inspect(VM &vm, int wanted, Snapshot &s, Hash title = dispatchTitle) {
    s = {};
    s.title = title;
    s.source = vm.source();
    if (!s.source || vm.kind(s.source) != sourceType || vm.word(s.source + 0x18) != activities)
        return false;
    const Ptr strip = vm.ptr(s.source + 0x28);
    const Ptr manager = vm.ptr(s.source + 0x10);
    if (vm.kind(strip) != 0x06B581AC || vm.ptr(strip + 0x18) != manager || !atRoot(vm, manager))
        return false;
    if ((vm.word(vm.ptr(manager) + 0x70) & 65535) != 72 ||
        (vm.word(vm.ptr(s.source) + 0x70) & 65535) != 80)
        return false;
    if (!activityTab(vm, manager, s)) return false;
    s.choices = vm.word(s.source + 0x38);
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
    // The game's selection handler resolves groups by their *original* index,
    // independently of this display cache. Only the extra tail key is ours.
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
            if (vm.word(obj + 12) == headingLayout && (vm.word(vm.ptr(obj) + 0x70) & 65535) >= 12)
                s.headingClass = vm.ptr(obj);
            if (title == sectionTitle && vm.word(obj + 8) == title) {
                if (s.owned || vm.word(obj + 16) != title || vm.word(obj + 12) != headingLayout)
                    return false;
                s.existing = -1;
                s.owned = true;
                s.slot = i;
            }
            ++s.headings;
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
        const bool own = kind == entryType && row.key == title && row.layout == markerTemplate &&
                         row.text == title && row.blip == row.destination;
        if (own || (kind == entryType && wanted > 0 && row.blip == wanted)) {
            if (s.existing || !row.blip) return false;
            s.existing = row.blip;
            s.owned = own;
            s.slot = i;
        }
    }
    return s.rowClass != 0 && s.headings != 0;
}

// The bound VM objects rotate in a ring when scrolling. Render descriptors
// are in screen order. Match the first logical row before walking both.
template<class VM>
bool checkWindow(VM &vm, const Snapshot &s, Hash &layout) {
    layout = 0;
    const Ptr rendered = vm.ptr(s.items + 0x118);
    const Ptr array = vm.ptr(s.list + 8);
    const unsigned visible = vm.word(s.items + 0x114);
    if (!rendered || !array || !visible || visible > s.count || visible != vm.word(s.list + 16) ||
        vm.word(array + 8) < visible)
        return false;
    const unsigned start = vm.word(s.items + 0x128);
    if (start > s.count - visible || vm.word(s.items + 0x138) != s.count)
        return false;
    const Ptr first = vm.ptr(s.wrappers[start] + 8);
    unsigned offset = 0;
    while (offset < visible && vm.ptr(array + 40 + 8 * offset) != first)
        ++offset;
    if (!first || offset == visible)
        return false;
    for (unsigned i = 0; i < visible; ++i) {
        const Ptr wrapper = s.wrappers[start + i];
        const Hash type = vm.word(rendered + 0x30 * i + 0x20);
        const unsigned cell = (offset + i) % visible;
        if (!type || type != vm.word(wrapper + 16) || vm.ptr(array + 40 + 8 * cell) != vm.ptr(wrapper + 8))
            return false;
        if (s.owned && start + i == s.slot)
            layout = type;
    }
    return true;
}

enum class Change { None, Added, Removed, Failed };
template<class VM>
Change sync(VM &vm, int wanted, Snapshot &s, unsigned &total, int &focus) {
    const bool heading = s.title == sectionTitle;
    if (heading && (!s.headingClass || (wanted && wanted != -1))) return Change::Failed;
    const bool legacy = s.owned && s.slot + 1 < s.count;
    // The tab bounds lookups independently of the cache. 0.9.62 had
    // 24 wrappers but only 23 addressable rows (16 choices + 7 headings).
    // Accept either the stock counts or the one extra row we own.
    const unsigned stock = s.count - unsigned(s.owned);
    if (s.rows != stock + unsigned(s.hasVT) || (wanted && stock >= s.recordCapacity))
        return Change::Failed;
    for (unsigned i = 0; i < stock; ++i) {
        const unsigned j = i + unsigned(s.owned && i >= s.slot);
        if (vm.word(s.at(i)) != vm.word(vm.ptr(s.wrappers[j] + 8) + 8))
            return Change::Failed;
    }
    const bool published = s.rows == s.count && s.choices == s.count - s.headings;
    if ((!legacy && published && s.existing == wanted) || (s.existing && !s.owned))
        return Change::None;
    const unsigned n = s.count, slot = s.slot;
    const bool add = wanted && !s.owned;
    const unsigned next = !wanted ? n - 1 : n + unsigned(add);
    const bool reuse = s.owned && wanted && s.existing == wanted;
    if (!next || next >= limit || (wanted && !reuse && (n >= s.capacity || n >= s.orderCapacity ||
        vm.word(indexAt(s.buckets, n)) != ~0u || vm.ptr(s.ref(n)))))
        return Change::Failed;

    // Use the unused dictionary cell to root the new wrapper during the
    // second allocation. No live key points to it until both objects exist.
    Ptr wrapper = reuse ? s.wrappers[slot] : 0;
    if (wanted && !reuse) {
        const auto current = [&] {
            Snapshot fresh;
            if (!inspect(vm, wanted, fresh, s.title) || fresh.count != n || fresh.slot != slot ||
                fresh.mapVersion != s.mapVersion || fresh.queueVersion != s.queueVersion ||
                fresh.rows != s.rows || fresh.version != s.version || fresh.hasVT != s.hasVT ||
                fresh.choices != s.choices || fresh.headings != s.headings ||
                fresh.existing != s.existing || fresh.capacity <= n || fresh.orderCapacity <= n)
                return false;
            s = fresh;
            return true;
        };
        wrapper = vm.makeRow(s.wrapperClass);
        if (!wrapper || !current() || vm.ptr(wrapper) != s.wrapperClass ||
            vm.ptr(s.ref(n)) || !vm.install(s.ref(n), wrapper))
            return Change::Failed;
        const Ptr row = vm.makeRow(heading ? s.headingClass : s.rowClass);
        if (!current()) {
            if (vm.source() == s.source && vm.ptr(s.map + 16) == s.entries &&
                vm.word(s.map + 24) == n && vm.ptr(s.ref(n)) == wrapper)
                vm.install(s.ref(n), 0);
            return Change::Failed;
        }
        wrapper = vm.ptr(s.ref(n));
        const Hash layout = heading ? headingLayout : markerTemplate;
        Row record{heading ? s.headingClass : s.rowClass, s.title, layout, s.title, {}, wanted, wanted, {}};
        if (!row || vm.ptr(row) != record.klass || vm.ptr(wrapper) != s.wrapperClass ||
            !vm.write(row + 8, &record.key, heading ? 12 : sizeof record - 8) ||
            !vm.install(wrapper + 8, row) || !vm.write(wrapper + 16, &layout, 4)) {
            vm.install(s.ref(n), 0);
            return Change::Failed;
        }
    }

    // No allocating calls while publishing. On a normal add the staged
    // wrapper already occupies the unused tail. Never shift stock entries.
    const unsigned tail = add ? n : n - 1;
    const unsigned oldHeader[] = {s.rows, s.version};
    Definition oldTail{};
    const bool editTab = s.rows != next;
    if (editTab && !vm.read(s.at(stock), oldTail)) {
        if (wanted && !reuse) vm.install(s.ref(n), 0);
        return Change::Failed;
    }
    bool changedTab = false;
    const auto put = [&](Ptr addr, unsigned v) { return vm.write(addr, &v, sizeof v); };
    const auto size = [&](unsigned count, unsigned delta) {
        const unsigned q[] = {count % s.orderCapacity, count, s.queueVersion + delta};
        const unsigned d[] = {count, s.mapVersion + delta};
        return vm.write(s.queue + 20, q, sizeof q) && vm.write(s.map + 24, d, sizeof d) &&
               put(s.source + 0x38, delta ? (heading ? stock - (s.headings - unsigned(s.owned)) : count - s.headings) : s.choices);
    };
    const auto tailKey = [&](bool live) {
        const unsigned key[] = {live ? tail : 0, live ? ~0u : 0, live ? tail : 0, 0};
        return vm.write(s.entry(tail), key, sizeof key) && put(indexAt(s.buckets, tail), live ? tail : ~0u) &&
               put(indexAt(s.order, tail), live ? tail : 0);
    };
    const auto rollback = [&] {
        if (changedTab) {
            vm.write(s.at(stock), &oldTail, sizeof oldTail);
            vm.write(s.definitions + 16, oldHeader, sizeof oldHeader);
        }
        for (unsigned i = slot; i < n; ++i)
            vm.install(s.ref(i), s.wrappers[i]);
        if (wanted && !reuse) vm.install(s.ref(n), 0);
        if (n != next) tailKey(!add);
        size(n, 0);
        return Change::Failed;
    };
    // Hot reload from <= 0.9.61 can leave a VT entry in the middle. Undo
    // just that previous shift before publishing the tail or removing VT.
    if (legacy) {
        for (unsigned i = slot; i + 1 < n; ++i)
            if (!vm.install(s.ref(i), s.wrappers[i + 1])) return rollback();
    }
    if (!add && (!vm.install(s.ref(tail), wrapper) || (wanted && !reuse && !vm.install(s.ref(n), 0))))
        return rollback();
    if ((n != next && !tailKey(add)) || !size(next, 1))
        return rollback();
    if (!publishTab(vm, s, next)) return rollback();
    changedTab = editTab;
    Snapshot check;
    if (!inspect(vm, wanted, check, s.title) || check.count != next || check.existing != wanted ||
        check.rows != next || check.hasVT != bool(wanted) || check.choices != next - check.headings ||
        (wanted && (!check.owned || check.slot != tail)))
        return rollback();
    if (!wanted && focus == int(next)) --focus;
    total = next;
    s = check;
    return wanted ? Change::Added : Change::Removed;
}

struct Refresh {
    const char *status{};
    unsigned loaded{}, total{}, slot{limit};
    Hash layout{};
    Hash tailLayout{};
};

// On 1.0.2.1 focus mode -3 asks the native renderer for the last window.
// On a long list, complete the cache before inserting and restore focus
// within this same callback, including when the second read fails.
template<class VM, class Reset>
Refresh refresh(VM &vm, int wanted, unsigned count, int focus, Reset reset) {
    // Going back from a race can retain the tab but clear all wrappers.
    // Retire our orphaned definition before the game asks its own marker
    // registry to resolve a mod-only key. Recreate the pair after filling.
    const Ptr previous = vm.source();
    if (previous && vm.word(previous + 0x18) == activities) {
        const Ptr manager = vm.ptr(previous + 0x10);
        Tab tab{};
        if (atRoot(vm, manager) && activityTab(vm, manager, tab) && tab.hasVT &&
            (tab.rows == count || tab.rows == count + 1)) {
            Snapshot cached;
            if ((!inspect(vm, wanted, cached) || !cached.owned) && publishTab(vm, tab, tab.rows - 1)) {
                count = tab.rows - 1;
                if (focus == int(count)) --focus;
                const unsigned choices = vm.word(previous + 0x38);
                unsigned selectable = 0;
                for (unsigned i = 0; i < count; ++i)
                    selectable += vm.word(tab.at(i) + 8) != 1;
                if (choices == selectable + 1)
                    vm.write(previous + 0x38, &selectable, sizeof selectable);
            }
        }
    }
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
    // A native registration with the same marker always takes precedence.
    if (s.existing && !s.owned) {
        if (needTail) reset(count, focus);
        out.status = "native marker retained";
        return out;
    }
    const auto result = sync(vm, wanted, s, out.total, focus);
    if (result == Change::Failed) {
        if (needTail) reset(count, focus);
        out.status = "model update failed";
        return out;
    }
    const bool rebind = needTail || result != Change::None || out.total != count;
    // Materialize the *new* last page, not just the original page used to
    // populate the cache. Require the VT template in that final screen slot.
    const bool probe = rebind && s.owned && window < out.total && focus != -3;
    if (rebind)
        reset(out.total, probe ? -3 : focus);
    Snapshot check;
    bool readable = inspect(vm, wanted, check);
    bool tailOk = true;
    if (probe) {
        tailOk = readable && check.owned && check.count == out.total && check.existing == wanted &&
                 check.slot + 1 == check.count && check.rows == check.count &&
                 check.choices == check.count - check.headings &&
                 checkWindow(vm, check, out.tailLayout) && out.tailLayout == markerTemplate;
        if (tailOk) {
            reset(out.total, focus);
            readable = inspect(vm, wanted, check);
        }
    }
    // Rebuilding can replace the entire cache with the stock rows. Do not
    // leave a renderer expecting one extra row if the VM discarded our tail.
    if (readable && wanted && !check.existing && check.count + 1 == out.total &&
        check.source == s.source && check.items == s.items) {
        out.total = check.count;
        if (check.hasVT && check.rows == out.total + 1)
            publishTab(vm, check, out.total);
        const unsigned choices = out.total - check.headings;
        if (check.choices == choices + 1)
            vm.write(check.source + 0x38, &choices, sizeof choices);
        reset(out.total, focus == int(out.total) ? focus - 1 : focus);
        out.status = "tail discarded, restored native count";
        return out;
    }
    if (!readable || check.count != out.total || check.existing != wanted) {
        if (probe && !tailOk && vm.source() == src && atRoot(vm, vm.ptr(src + 0x10)))
            reset(count, focus);
        out.status = "model changed on rebind";
        out.total = check.count;
        return out;
    }
    out.slot = check.slot;
    if (check.owned && (!tailOk || check.rows != check.count || check.choices != check.count - check.headings ||
                        check.slot + 1 != check.count || vm.word(check.items + 0x114) < window ||
                        !checkWindow(vm, check, out.layout) || (focus == -3 && out.layout != markerTemplate))) {
        out.layout = 0;
        if (sync(vm, 0, check, out.total, focus) == Change::Removed) {
            reset(out.total, focus);
            out.slot = limit;
            out.status = "invalid window, restored native list";
        } else {
            out.status = "window recovery failed";
        }
        return out;
    }
    if (out.layout == markerTemplate) out.tailLayout = out.layout;
    out.status = result == Change::Removed ? "removed" : !wanted ? "no offer" :
                 out.layout == markerTemplate ? "VT bound" :
                 out.tailLayout == markerTemplate ? "VT last page verified" : "VT cached, off screen";
    return out;
}

struct Offers {
    int ids[sizeof depotTitles / sizeof *depotTitles]{};
};
inline bool sectionKey(Hash key) {
    if (key == sectionTitle) return true;
    for (Hash title : depotTitles) if (key == title) return true;
    return false;
}

// Keep native indices fixed. Only retire an exact, contiguous suffix owned
// by VT. A race list can have the same source title but a nonempty path.
template<class VM, class Reset>
Refresh board(VM &vm, const Offers &offers, int single, unsigned count, int focus, Reset reset) {
    Ptr source = vm.source();
    Ptr manager = vm.ptr(source + 16);
    Tab tab{};
    if (!source || vm.word(source + 24) != activities || !atRoot(vm, manager) ||
        !activityTab(vm, manager, tab)) {
        reset(count, focus);
        return {};
    }
    Hash keys[1 + sizeof depotTitles / sizeof *depotTitles]{};
    int ids[sizeof keys / sizeof *keys]{};
    unsigned size = 0;
    for (unsigned i = 0; i < sizeof offers.ids / sizeof *offers.ids; ++i) {
        if (offers.ids[i] <= 0) continue;
        if (!size) { keys[size] = sectionTitle; ids[size++] = -1; }
        keys[size] = depotTitles[i];
        ids[size++] = offers.ids[i];
    }
    unsigned stock = tab.rows;
    while (stock) {
        Definition d{};
        if (!vm.read(tab.at(stock - 1), d) || !sectionKey(d.key) || !d.vt(d.key)) break;
        --stock;
    }
    if (stock == tab.rows && !size) return refresh(vm, single, count, focus, reset);
    // Returning from a stock group may discard all cached wrappers.
    if (stock < tab.rows && !vm.word(vm.ptr(manager + 40) + 24) &&
        (count == tab.rows || count == stock)) {
        while (tab.rows > stock) {
            tab.title = vm.word(tab.at(tab.rows - 1));
            tab.hasVT = true;
            if (!publishTab(vm, tab, tab.rows - 1)) break;
            --tab.rows;
            ++tab.version;
        }
        count = tab.rows;
        if (focus >= int(count)) focus = 0;
        unsigned choices = 0;
        for (unsigned i = 0; i < count; ++i) choices += vm.word(tab.at(i) + 8) != 1;
        vm.write(source + 56, &choices, 4);
    }
    reset(count, focus);
    Snapshot s;
    Refresh out{};
    out.loaded = out.total = count;
    out.status = "section layout unavailable";
    if (!inspect(vm, 0, s)) return out;
    const unsigned window = vm.word(s.items + 0x114);
    if (s.count == window && window < count && count <= window * 2 &&
        !vm.word(s.items + 0x128) && vm.word(s.items + 0x138) == count) {
        reset(count, -3);
        if (!inspect(vm, 0, s) || s.count != count) {
            reset(count, focus);
            return out;
        }
    }
    const auto restore = [&] {
        reset(out.total, focus);
        return out;
    };
    if (s.owned) {
        if (sync(vm, 0, s, out.total, focus) != Change::Removed) return restore();
        stock = s.count;
    }
    if (s.rows != s.count || s.count != out.total || stock > s.count) return restore();
    auto trim = [&] {
        while (out.total > stock) {
            const Hash key = vm.word(s.at(out.total - 1));
            if (!sectionKey(key) || !inspect(vm, 0, s, key) || !s.hasVT || !s.owned ||
                s.slot + 1 != s.count || s.count != out.total ||
                sync(vm, 0, s, out.total, focus) != Change::Removed) return false;
        }
        return true;
    };
    bool same = size + stock == s.count;
    for (unsigned i = 0; same && i < size; ++i) {
        const Ptr row = vm.ptr(s.wrappers[stock + i] + 8);
        same = vm.word(s.at(stock + i)) == keys[i] && vm.word(row + 8) == keys[i] &&
               vm.word(row + 16) == keys[i] && (!i || vm.word(row + 32) == unsigned(ids[i]));
    }
    if (!same) {
        if (!trim()) return restore();
        if (!size) {
            out.status = "section removed";
            if (single) return refresh(vm, single, out.total, focus, reset);
            return restore();
        }
        if (stock + size > s.capacity || stock + size > s.orderCapacity ||
            stock + size > s.recordCapacity || stock + size >= limit) {
            out.status = "section capacity unavailable";
            return restore();
        }
        for (unsigned i = 0; i < size; ++i) {
            if (!inspect(vm, ids[i], s, keys[i]) || s.existing ||
                sync(vm, ids[i], s, out.total, focus) != Change::Added) {
                if (inspect(vm, 0, s)) trim();
                out.status = "section allocation failed";
                return restore();
            }
        }
    }
    if (!size) return restore();
    reset(out.total, -3);
    if (!inspect(vm, ids[size - 1], s, keys[size - 1]) || s.count != out.total ||
        s.rows != s.count || s.choices != s.count - s.headings ||
        vm.word(s.items + 0x128) > stock || !checkWindow(vm, s, out.tailLayout) ||
        out.tailLayout != markerTemplate) {
        if (s.count == out.total && s.rows == s.count) trim();
        out.status = "section window unavailable";
        return restore();
    }
    out.slot = stock;
    out.status = "section last page verified";
    return restore();
}
} // namespace activityIndex
