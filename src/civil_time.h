#pragma once
#include <time.h>
#include <stdint.h>
#include <string.h>

// Parse a wall-clock value in the currently configured TZ, rejecting normalized
// dates and spring-forward gaps. Repeated autumn times use libc's DST choice.
inline bool parseLocalTime(const char* input, time_t& result) {
  if (!input || strlen(input)!=16 || input[4]!='-' || input[7]!='-' || input[10]!='T' || input[13]!=':') return false;
  for (int i=0;i<16;i++) if (i!=4 && i!=7 && i!=10 && i!=13 && (input[i]<'0' || input[i]>'9')) return false;
  const int year=(input[0]-'0')*1000+(input[1]-'0')*100+(input[2]-'0')*10+input[3]-'0';
  const int month=(input[5]-'0')*10+input[6]-'0', day=(input[8]-'0')*10+input[9]-'0';
  const int hour=(input[11]-'0')*10+input[12]-'0', minute=(input[14]-'0')*10+input[15]-'0';
  if(year<2023 || year>2106 || month<1 || month>12 || day<1 || day>31 || hour>23 || minute>59) return false;
  struct tm tmValue = {}; tmValue.tm_year=year-1900;tmValue.tm_mon=month-1;tmValue.tm_mday=day;tmValue.tm_hour=hour;tmValue.tm_min=minute;tmValue.tm_isdst=-1;
  const time_t t=mktime(&tmValue);
  if(t<1700000000 || uint64_t(t)>UINT32_MAX) return false;
  struct tm check = {}; if(!localtime_r(&t,&check)) return false;
  if(check.tm_year!=year-1900 || check.tm_mon!=month-1 || check.tm_mday!=day || check.tm_hour!=hour || check.tm_min!=minute) return false;
  result=t;return true;
}
