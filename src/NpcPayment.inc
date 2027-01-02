// Included inside mule. Quotes and bank operations run on the script thread.
namespace npcPayment {
// Read the two retail database descriptors for resale only. The freight
// catalogue and every operation which changes it belong to SprayGate.
struct Rows {
    uint8_t *data;
    uint16_t count, capacity;
    uint32_t extra;
    bool valid() const { return data && count && count <= capacity; }
};
static_assert(sizeof(Rows)==16);
inline bool unchanged(const Rows &a,const Rows &b) { return !memcmp(&a,&b,sizeof a); }
template<class T> static T load(const void *p) {
    T result{};
    SIZE_T bytes{};
    return p && ReadProcessMemory(GetCurrentProcess(),p,&result,sizeof result,&bytes) &&
           bytes==sizeof result ? result : T{};
}
#ifdef MULE_TEST
template<class T> static T &field(uint8_t *p,size_t offset=0) {
    return *reinterpret_cast<T *>(p+offset);
}
static Rows list(void *p,size_t n) { return {static_cast<uint8_t *>(p),uint16_t(n),uint16_t(n),0}; }
#endif
using transport::bank::Booking;
using transport::bank::Payment;
using transport::bank::State;
enum class Result { Pending, Paid, Failed, Unverified };
constexpr int maxBalance = 999'999'999; // VISE scarlett::kMaxCashBalance
static Payment payment{};

// The shop's find() is for owned copies. Read the live, sorted tables through
// memRead and keep no row pointers between frames or shop catalogue switches.
static const uint8_t *lookup(Rows rows, size_t stride, uint32_t sku) {
    if (!rows.valid() || !sku || sku == UINT32_MAX) return nullptr;
    unsigned lo = 0, hi = rows.count;
    while (lo < hi) {
        const unsigned mid = (lo + hi) / 2;
        const auto *p = rows.data + mid * stride;
        const auto key = load<uint32_t>(p);
        if (!key) return nullptr;
        if (key < sku) lo = mid + 1;
        else if (key > sku) hi = mid;
        else {
            if ((mid && load<uint32_t>(p - stride) == sku) ||
                (mid + 1 < rows.count && load<uint32_t>(p + stride) == sku) ||
                load<uint32_t>(p + 16) != sku) return nullptr;
            return p;
        }
    }
    return nullptr;
}

// The player's $3,850 sale for SKU F856EFDB identifies this cash line
// uniquely among the seven resale entries. Resolve it by key for each SKU.
constexpr uint32_t resaleType = 0xF6F67907u;
template<class Match>
static int halfResale(Rows kinds, Rows resale, uint32_t sku, Match matches) {
    const auto *item = lookup(kinds, 104, sku);
    if (!item || load<uint32_t>(item + 24) != 0xDD245B9Cu) return 0;
    const auto spec = load<uint32_t>(item + 48);
    if (!spec || spec == UINT32_MAX || !matches(spec)) return 0;
    const auto *price = lookup(resale, 40, sku);
    if (!price) return 0;
    const Rows options = load<Rows>(price + 24);
    if (!options.valid() || options.count > 32) return 0;
    uint32_t dollars{};
    for (unsigned i = 0; i < options.count; ++i) {
        const auto *line = options.data + i * 48;
        const auto type = load<uint32_t>(line);
        if (!type) return 0;
        if (type != resaleType) continue;
        const Rows money = load<Rows>(line + 16);
        if (dollars || !money.valid() || money.count != 1 ||
            load<uint32_t>(money.data) != 0x7C407083u) return 0;
        dollars = load<uint32_t>(money.data + 4);
        if (!dollars || dollars > maxBalance) return 0;
    }
    return int(dollars / 2);
}

#ifdef MULE_TEST
static int mockQuote{};
static Result mockResult{Result::Pending};
static int quote(Entity) { return mockQuote; }
#else
static int quote(Entity car) {
    namespace v = vise::natives::VEHICLE;
    size_t bytes{};
    auto *base = static_cast<uint8_t *>(getGameImage(&bytes));
    if (!base || !game::supportedImage(getGameVersion(), bytes) ||
        !alive(car) || !IS_ENTITY_A_VEHICLE(car)) return 0;
    const uint64_t key = model(car);
    const auto spec = game::invoke<uint32_t>(v::_GET_CURRENT_VEHICLE_ITEM, car);
    if (!key || !spec || spec == UINT32_MAX ||
        game::invoke<uint64_t>(v::_GET_VEHICLE_MODEL_FROM_ITEM, spec) != key) return 0;
    const auto sku = game::invoke<uint32_t>(v::_GET_ITEM_VARIANT, spec);
    auto *items = load<uint8_t *>(base + 0xABB75A0);
    auto *costs = load<uint8_t *>(base + 0xABB9AA8);
    if (!items || !costs) return 0;
    const auto kinds = load<Rows>(items + 88), resale = load<Rows>(costs + 96);
    // Two factory descriptors can map to the same SKU. In that case check
    // the model on both sides, never borrow a price from another SKU.
    const int amount = halfResale(kinds, resale, sku, [&](uint32_t published) {
        return published == spec ||
               game::invoke<uint64_t>(v::_GET_VEHICLE_MODEL_FROM_ITEM, published) == key;
    });
    if (load<uint8_t *>(base + 0xABB75A0) != items || load<uint8_t *>(base + 0xABB9AA8) != costs ||
        !unchanged(kinds, load<Rows>(items + 88)) ||
        !unchanged(resale, load<Rows>(costs + 96))) return 0;
    char line[160];
    snprintf(line, sizeof line, "NPC BuckMe: model=%016llx spec=%08x sku=%08x resaleType=%08x offer=%d",
             key, spec, sku, resaleType, amount);
    logLine(line);
    return amount;
}
#endif

static bool begin(int amount) {
    return payment.state == State::Idle && amount <= maxBalance && payment.start(amount, false);
}

template<class Read, class Submit>
static Result advance(Payment &p, float dt, Read read, Submit submit) {
    p.tick(dt, read, [&](int amount) {
        // Avoid the bank adapter's automatic partial deposit at the ceiling.
        return p.before > maxBalance - amount ? Booking{State::Full} : submit(amount);
    });
    switch (p.state) {
    case State::Waiting: case State::Submitted: return Result::Pending;
    case State::Confirmed: return p.submitted == p.due ? Result::Paid : Result::Unverified;
    case State::Unverified: return Result::Unverified;
    default: return Result::Failed;
    }
}

static Result tick(float dt) {
    if (payment.state == State::Idle) return Result::Failed;
#ifdef MULE_TEST
    (void)dt;
    return mockResult;
#else
    const auto previous = payment.state;
    const Result result = advance(payment, dt, [](bool refresh) -> int64_t {
        game::Call call;
        call.push(uint32_t(refresh));
        if (!call.submit(0x5649534542414E4Bull) || !call.ctx.return_count) return -1;
        return static_cast<int64_t>(call.ctx.returns[0]);
    }, [](int amount) {
        return transport::bank::deposit(game::image.base_address, game::image.image_size,
                                        game::image.coff_timestamp, amount);
    });
    if (payment.state != previous) {
        char line[192];
        snprintf(line, sizeof line, "NPC BuckMe: state=%u due=%d submitted=%lld before=%lld after=%lld",
                 unsigned(payment.state), payment.due, payment.submitted, payment.before, payment.after);
        logLine(line);
        if (result != Result::Pending) {
            using Id = uiText::Id;
            const auto id = result == Result::Paid ? Id::Paid :
                            payment.state == State::Confirmed ? Id::Partial :
                            payment.state == State::Full ? Id::Full :
                            payment.state == State::Refused ? Id::Refused :
                            result == Result::Unverified ? Id::VerifyBank : Id::Unavailable;
            const auto *message = uiText::get(id);
            transport::bank::status(message);
            if (result != Result::Paid)
                game::invoke<uint32_t>(0x5649534553554231ull, message, 5500);
        }
    }
    return result;
#endif
}

static void stop() {
    if (payment.state == State::Submitted)
        logLine("NPC BuckMe: stopped after submission, no retry.");
    payment = {};
}
} // namespace npcPayment
