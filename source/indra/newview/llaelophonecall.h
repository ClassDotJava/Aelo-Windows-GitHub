/** Calls that ring on the Aelo Phone. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
class LLFloater;
class LLSD;

namespace AeloPhoneCall
{
// A one-to-one call asks to be answered: while "Calls ring on the phone" is
// on, the phone comes out to answer it as a Face Call and the classic call
// window waits out of sight. It answers every other call, and this one
// whenever the phone is put away.
void ring(LLFloater* window, const LLSD& invite);
}
