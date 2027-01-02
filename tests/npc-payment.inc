static void testNpcPayment() {
    namespace np = mule::npcPayment;
    using np::field;
    using np::list;
    using np::Result;
    using np::State;

    // Repro: $57,000 retail, $3,850 player resale. Match by key regardless of row order.
    constexpr uint32_t sku = 0xF856EFDBu, spec = 0x6E011784u;
    alignas(8) uint8_t items[3][104]{}, prices[3][40]{}, options[7][48]{};
    constexpr uint32_t keys[]{0x30AA1CF3u, 0x4481941Cu, 0xF6F67907u, 0xB5A20449u,
                              0xC4B41483u, 0xE93EDD98u, 0x8B79220Eu};
    constexpr uint32_t values[]{1800, 10000, 3850, 7150, 4550, 2300, 1800};
    uint32_t money[7][2]{};
    for (unsigned i = 0; i < 7; ++i) {
        money[i][0] = 0x7C407083u;
        money[i][1] = values[i];
        field<uint32_t>(options[i]) = keys[i];
        field<np::Rows>(options[i], 16) = list(money[i], 1);
    }
    auto &cash = money[2];
    for (unsigned i = 0; i < 3; ++i) {
        field<uint32_t>(items[i]) = field<uint32_t>(items[i], 16) = sku + i;
        field<uint32_t>(prices[i]) = field<uint32_t>(prices[i], 16) = sku + i - 2;
    }
    field<uint32_t>(items[0], 24) = 0xDD245B9Cu;
    field<uint32_t>(items[0], 48) = spec;
    field<np::Rows>(prices[2], 24) = list(options, 7);
    bool aliases = false;
    auto quote = [&] {
        return np::halfResale(list(items, 3), list(prices, 3), sku, [&](uint32_t id) {
            return id == spec || (aliases && id == spec + 1);
        });
    };
    assert(quote() == 1925);
    field<uint32_t>(options[2]) = 0xC96FEC6Bu;
    cash[1] = 57000;
    assert(!quote()); // No retail fallback if the resale line is absent.
    field<uint32_t>(options[2]) = keys[2];
    cash[1] = 3150;
    assert(quote() == 1575);
    cash[1] = 3851;
    assert(quote() == 1925);
    cash[1] = UINT32_MAX;
    assert(!quote());
    cash[1] = 3850;
    cash[0] = 1;
    assert(!quote());
    cash[0] = 0x7C407083u;
    field<uint32_t>(options[0]) = keys[2];
    assert(!quote());
    field<uint32_t>(options[0]) = keys[0];
    field<uint32_t>(items[0], 48) = spec + 1;
    assert(!quote());
    aliases = true;
    assert(quote() == 1925);
    field<uint32_t>(items[0], 48) = spec;
    field<uint32_t>(prices[2], 16) = sku - 1;
    assert(!quote());
    field<uint32_t>(prices[2], 16) = sku;
    field<np::Rows>(options[2], 16).count = 2;
    assert(!quote());

    int64_t balance = 100;
    int attempts = 0;
    auto read = [&](bool refresh) { assert(!refresh); return balance; };
    np::Booking reply{State::Waiting};
    auto submit = [&](int amount) {
        assert(amount == 1925);
        ++attempts;
        return reply;
    };
    auto step = [&](float dt = .25f) { return np::advance(np::payment, dt, read, submit); };
    np::stop();
    assert(!np::begin(-1) && !np::begin(0) && !np::begin(np::maxBalance + 1));
    assert(np::begin(1925) && !np::begin(1925));
    assert(step() == Result::Pending && attempts == 1);
    reply = {State::Submitted, 1925};
    assert(step() == Result::Pending && attempts == 2);
    assert(step() == Result::Pending && !np::begin(1925));
    balance += 1925;
    assert(step() == Result::Paid && step() == Result::Paid && attempts == 2);
    assert(!np::begin(1925));
    np::stop();
    balance = np::maxBalance - 1924;
    assert(np::begin(1925) && step() == Result::Failed && attempts == 2);
    np::stop();
    balance = -1;
    assert(np::begin(1925) && step(8.f) == Result::Failed && attempts == 2);
    np::stop();
    balance = 100;
    assert(np::begin(1925) && step() == Result::Pending);
    assert(step(8.f) == Result::Unverified && step() == Result::Unverified && attempts == 3);
    np::stop();
    reply = {State::Submitted, 50};
    assert(np::begin(1925) && step() == Result::Pending);
    balance += 50;
    assert(step() == Result::Unverified && attempts == 4);
    np::stop();
    reply = {State::Refused};
    assert(np::begin(1925) && step() == Result::Failed && attempts == 5);
    np::stop();
    assert(step() == Result::Failed && attempts == 5);
    puts("PASS NPC half resale $3850 -> $1925, BuckMe full settlement only, duplicate, ceiling, timeout and refusal");
}
