#include <cassert>
#include <cstdlib>
#include <ctime>
#include "civil_time.h"

int main() {
  setenv("TZ","MSK-3",1);tzset();
  time_t t=0;assert(parseLocalTime("2025-06-01T15:30",t));
  struct tm utc={};gmtime_r(&t,&utc);assert(utc.tm_year==125 && utc.tm_mon==5 && utc.tm_mday==1 && utc.tm_hour==12 && utc.tm_min==30);
  assert(parseLocalTime("2024-02-29T12:00",t));
  const char* invalid[]={"", "2025-02-29T12:00", "2025-04-31T12:00", "2025-01-01T24:00", "2025-01-01T12:60", "2025-1-01T12:00", "2025-01-01 12:00", "2025-01-01T12:00:00", "2022-01-01T12:00", "2107-01-01T12:00"};
  for(const char* text:invalid)assert(!parseLocalTime(text,t));
  setenv("TZ","CET-1CEST,M3.5.0,M10.5.0/3",1);tzset();
  assert(!parseLocalTime("2025-03-30T02:30",t)); // nonexistent spring-forward hour
  assert(parseLocalTime("2025-03-30T03:30",t));
  assert(parseLocalTime("2025-10-26T02:30",t)); // ambiguous: libc chooses DST side
}
