/** An invitation to sign in to the shop, from the side of the screen. SPDX-License-Identifier: LGPL-2.1-only
 *
 * For people whose avatar is not signed in to the Aelo shop: a bubble with
 * their picture comes in from the right, says hey and unfolds into a small
 * card that wears real decorations. "No thanks" closes it, "Don't show this
 * again" keeps it away. Help > Share with Friends shows it at any time.
 * Look and motion: design/shop-invite-2026/mockup.html. */
#pragma once

namespace AeloShopInvite
{
// Every frame after login.
void update();
}
