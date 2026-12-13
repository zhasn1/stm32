// Reverb model tuning values
//
// Written by Jezar at Dreampoint, June 2000
// http://www.dreampoint.co.uk
// This code is public domain
// https://github.com/sinshu/freeverb

#ifndef _tuning_
#define _tuning_

const int numcombs = 8;
const int numallpasses = 4;
const float muted = 0;
const float fixedgain = 0.015f;
const float scalewet = 3;
const float scaledry = 2;
const float scaledamp = 0.4f;
const float scaleroom = 0.28f;
const float offsetroom = 0.7f;
const float initialroom = 0.5f;
const float initialdamp = 0.5f;
const float initialwet = 1 / scalewet;
const float initialdry = 0;
const float initialwidth = 1;
const float initialmode = 0;
const float freezemode = 0.5f;
const int stereospread = 23;

// These values assume 44.1KHz sample rate
// they will probably be OK for 48KHz sample rate
// but would need scaling for 96KHz (or other) sample rates.
// The values were obtained by listening tests.
//
// Scaled to 48 kHz (each 44.1 kHz value x 48000/44100,
// rounded). stereospread stays 23 samples.
const int combtuningL1 = 1215;
const int combtuningR1 = combtuningL1 + stereospread;
const int combtuningL2 = 1293;
const int combtuningR2 = combtuningL2 + stereospread;
const int combtuningL3 = 1390;
const int combtuningR3 = combtuningL3 + stereospread;
const int combtuningL4 = 1476;
const int combtuningR4 = combtuningL4 + stereospread;
const int combtuningL5 = 1548;
const int combtuningR5 = combtuningL5 + stereospread;
const int combtuningL6 = 1623;
const int combtuningR6 = combtuningL6 + stereospread;
const int combtuningL7 = 1695;
const int combtuningR7 = combtuningL7 + stereospread;
const int combtuningL8 = 1760;
const int combtuningR8 = combtuningL8 + stereospread;
const int allpasstuningL1 = 605;
const int allpasstuningR1 = allpasstuningL1 + stereospread;
const int allpasstuningL2 = 480;
const int allpasstuningR2 = allpasstuningL2 + stereospread;
const int allpasstuningL3 = 371;
const int allpasstuningR3 = allpasstuningL3 + stereospread;
const int allpasstuningL4 = 245;
const int allpasstuningR4 = allpasstuningL4 + stereospread;

#endif //_tuning_

// ends
