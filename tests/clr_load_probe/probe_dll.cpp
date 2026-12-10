#ifdef USE_LHWM
#include "lhwm-cpp-wrapper.h"
// Pulls the wrapper's /clr objects into the image, as the plugins do. Never called.
extern "C" __declspec(dllexport) float probe_never_called() { return LHWM::GetSensorValue("never"); }
#else
extern "C" __declspec(dllexport) float probe_never_called() { return 0.f; }
#endif
