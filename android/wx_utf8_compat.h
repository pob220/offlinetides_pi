#pragma once
#include <string>
#include <wx/string.h>
// The Android host uses wxWidgets 3.1, without the std::string overload.
inline wxString OfflineTidesFromUTF8(const std::string& value) {
  return wxString::FromUTF8(value.c_str());
}
inline wxString OfflineTidesFromUTF8(const char* value) {
  return wxString::FromUTF8(value);
}
