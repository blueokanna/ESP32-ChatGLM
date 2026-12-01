#pragma once

#include "cloud.h"

void beginSpeech();
void speakReply(const String &reply);
CloudResult recordAndTranscribe(String &prompt);
