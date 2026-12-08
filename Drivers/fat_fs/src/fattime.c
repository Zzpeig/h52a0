

#include "integer.h"
#include "fattime.h"
#include "rtc.h"

DWORD get_fattime (void)
{
    uint8_t hour = 0, min = 0, sec = 0, ampm = 0;
    uint8_t year = 0, month = 0, day = 0, week = 0;

    rtc_get_time(&hour, &min, &sec, &ampm);
    rtc_get_date(&year, &month, &day, &week);

    /* pack into FatFS DWORD: bit31:25=year-1980, bit24:21=month, bit20:16=day,
       bit15:11=hour, bit10:5=min, bit4:0=sec/2 */
    return ((DWORD)(year + 2000U - 1980U) << 25)
         | ((DWORD)month << 21)
         | ((DWORD)day   << 16)
         | ((DWORD)hour  << 11)
         | ((DWORD)min   <<  5)
         | ((DWORD)sec   >>  1);
}

