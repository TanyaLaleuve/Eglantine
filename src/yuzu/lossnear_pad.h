// SPDX-License-Identifier: GPL-3.0-or-later
// (lossnear) The Lossnear console's virtual pad. Added by the TanyaLaleuve/Eglantine fork, see lossnear_pad.cpp.

#pragma once

#include <memory>
#include <string>

namespace InputCommon {
class InputSubsystem;
}

namespace Lossnear {

/// Starts reading the named pipe <channel> (the bare name, without \\.\pipe\) on a thread of its own and feeds
/// player 1 through the virtual gamepad engine. No effect the second time, or outside Windows.
void StartVirtualPad(std::shared_ptr<InputCommon::InputSubsystem> input, const std::string& channel);

/// True while the Lossnear application is at the other end of the pipe.
bool VirtualPadConnected();

} // namespace Lossnear
