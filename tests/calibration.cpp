#include <cassert>
#include <ArduinoJson.h>
#include "calibration.h"

int main() {
  struct Test { const char* json; bool valid; double expected; };
  const Test cases[] = {
    {"{\"value\":450}",true,450}, {"{\"value\":23.5}",true,23.5},
    {"{\"value\":0.001}",true,0.001}, {"{\"value\":1000000}",true,1000000},
    {"{\"value\":0}",false,0}, {"{\"value\":-1}",false,0},
    {"{\"value\":0.0001}",false,0}, {"{\"value\":1000001}",false,0},
    {"{\"value\":\"450\"}",false,0}, {"{\"value\":true}",false,0},
    {"{\"value\":null}",false,0}, {"{}",false,0}, {"{\"value\":1e300}",false,0}
  };
  for (const auto& test : cases) {
    StaticJsonDocument<128> doc;
    assert(!deserializeJson(doc,test.json));
    double result = 99;
    const bool valid = parseManualCoefficient(doc["value"], result);
    assert(valid == test.valid);
    if (valid) assert(result == test.expected);
    else assert(result == 99);
  }
}
