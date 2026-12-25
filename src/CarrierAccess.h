#pragma once

#include "../common/Native.h"

namespace mule::carrierAccess {
struct DeckState {
    bool stowed;
    bool lowered;
};

struct Footprint {
    float left, right, rear, front;
};

bool isCarrierModel(uint64_t model);
bool isTrackedModel(uint64_t model);
bool hasTransportBed(Entity truck);
bool canAcceptCargo(Entity truck);
DeckState deckState(Entity truck);
Footprint loadedFootprint(Entity truck, uint64_t truckModel, Footprint body);
bool isNativeLoad(Entity truck, Entity cargo);
}
