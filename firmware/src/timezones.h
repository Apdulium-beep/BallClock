#pragma once
// Modern civil UTC offsets are whole quarter-hours. An arbitrary one-minute
// slider used to allow +06:56 instead of +07:00, producing a four-minute error.
inline bool timezoneValid(int minutes){return minutes>=-720&&minutes<=840&&minutes%15==0;}
inline int timezoneRounded(int minutes){if(minutes<-720)return -720;if(minutes>840)return 840;return ((minutes+(minutes>=0?7:-7))/15)*15;}
