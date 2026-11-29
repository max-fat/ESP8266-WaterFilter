#pragma once
#include <ArduinoJson.h>
#include <math.h>

// JSON must contain a finite numeric coefficient, not a string or boolean.
inline bool parseManualCoefficient(JsonVariantConst raw, double& value) {
  if (!raw.is<double>()) return false;
  const double candidate = raw.as<double>();
  if (!isfinite(candidate) || candidate < 0.001 || candidate > 1000000.0) return false;
  value = candidate;
  return true;
}
