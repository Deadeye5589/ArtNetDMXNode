#pragma once
#include <Arduino.h>

// Minimal NetBIOS name service responder (RFC 1002, UDP 137).
// Answers name queries (NB) and node status requests (NBSTAT, used by
// `nbtstat -A` and IP scanners such as Advanced IP Scanner / Angry IP).
void netbiosBegin(const String &hostname);
void netbiosLoop();  // call often from loop()
