// SPDX-License-Identifier: GPL-3.0-or-later
// (lossnear) The Lossnear console's text input. Added by the TanyaLaleuve/Eglantine fork, see lossnear_text.cpp.

#pragma once

#include <optional>
#include <string>

namespace Lossnear {

/// What the player typed on the Lossnear on-screen keyboard: accepted or given up, and the text.
struct TextInputReply {
    bool accepted = false;
    std::u16string text;
};

/// True when Lossnear handed a text input pipe (LOSSNEAR_TEXT_INPUT_PIPE).
bool TextInputAvailable();

/// Asks Lossnear for a text through its pipe and waits for the answer (blocking: call it off the GUI thread).
/// std::nullopt when there is no pipe or it does not answer: the caller falls back to its own keyboard.
std::optional<TextInputReply> AskText(const std::u16string& prompt, const std::u16string& initial,
                                      int max_length);

} // namespace Lossnear
