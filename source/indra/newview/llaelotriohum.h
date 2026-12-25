// SPDX-License-Identifier: LGPL-2.1-only
#ifndef LL_AELOTRIOHUM_H
#define LL_AELOTRIOHUM_H
#include "stdtypes.h"
// What can be heard quietly behind Chroma and Ghostlight: one file per theme,
// its parts one after the other, all of one length, round and round.
namespace AeloTrioHum
{
constexpr S32 Most=4;
// Every frame while the theme is on the screen: how loud each part should be,
// from 0 to 1. They swell and fade by themselves, and nothing is read from the
// disk before one of them is wanted. Quiet when the theme's sounds are off.
void play(const char* theme,S32 parts,const F32* gains);
void stop();
}
#endif
