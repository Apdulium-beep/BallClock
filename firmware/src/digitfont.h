#pragma once
// Ten digits, five rows each. Each hexadecimal nibble encodes four balls.
constexpr char DIGIT_DIAG[] = "35556464443471634656556447124731356344443575635646";
constexpr char DIGIT_CLASSIC[] = "350ac224483462c3468c156883168c316ac34444356ac3568c";
inline unsigned digitBits(char c) { return c>='a' ? c-'a'+10 : c-'0'; }
