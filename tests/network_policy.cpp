#include <cassert>
#include <cstdint>
#include "network_policy.h"
using P = NetworkPolicy;
int main() {
  { P p; assert(p.update(false,false,false,0)==P::StartAP); assert(p.update(false,false,true,1)==P::None); }
  { P p;
    assert(p.update(false,true,false,100)==P::None);
    assert(p.update(false,true,false,12099)==P::None);
    assert(p.update(false,true,false,12100)==P::StartAP);
    assert(p.update(false,true,true,12101)==P::None);
    assert(p.update(true,true,true,13000)==(P::Connected|P::StopAP));
    // If AP shutdown failed, retry until it actually stops.
    assert(p.update(true,true,true,13001)==P::StopAP);
    assert(p.update(true,true,false,13002)==P::None);
    assert(p.update(false,true,false,14000)==P::Disconnected);
    assert(p.update(true,true,false,15000)==P::Connected);
    assert(p.update(true,true,false,30000)==P::None);
    assert(p.update(false,true,false,40000)==P::Disconnected);
    assert(p.update(false,true,false,51999)==P::None);
    assert(p.update(false,true,false,52000)==P::StartAP);
    assert(p.update(true,true,true,53000)==(P::Connected|P::StopAP));
  }
  { P p; assert(p.update(true,true,false,0)==P::Connected);assert(p.update(true,true,false,12000)==P::None); }
  { P p; assert(p.update(false,true,false,UINT32_MAX-5000)==P::None);assert(p.update(false,true,false,6998)==P::None);assert(p.update(false,true,false,6999)==P::StartAP); }
}
