#pragma once

#include <string>

// Cross-platform clipboard operations.
// Implementation is in Clipboard.cpp (Windows) or ClipboardLinux.cpp (Linux).

bool copyToClipboard(const std::string& text);
std::string pasteFromClipboard();