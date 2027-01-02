#pragma once

#include <cstdint>
#include "../common/Native.h"

namespace transport::mission {
bool usesCarrier(Entity truck);
void install();
void requestReset();
bool surveyEnabled();
void enableSurvey(bool on);
int surveyIndex();
void selectSurvey(int index);
unsigned surveyOptions(const char **options, unsigned capacity);
void shutdownPhone();
void requestRouteAction(unsigned index);
void tick(float dt);
}
