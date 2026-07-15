#pragma once

#include <string>

// Minimal key tables for ImGui::Hotkey (vendored widgets.cpp)

inline const char* GetKeyNameText(int k) {
  static const char* names[256] = {};
  static bool init = false;
  if (!init) {
    for (int i = 0; i < 256; ++i)
      names[i] = "?";
    names[0] = "None";
    names[1] = "LB";
    names[2] = "RB";
    names[4] = "MB";
    names[8] = "Back";
    names[9] = "Tab";
    names[13] = "Enter";
    names[16] = "Shift";
    names[17] = "Ctrl";
    names[18] = "Alt";
    names[20] = "Caps";
    names[27] = "Esc";
    names[32] = "Space";
    names[33] = "PgUp";
    names[34] = "PgDn";
    names[35] = "End";
    names[36] = "Home";
    names[37] = "Left";
    names[38] = "Up";
    names[39] = "Right";
    names[40] = "Down";
    names[45] = "Ins";
    names[46] = "Del";
    for (int i = 0; i < 10; ++i) {
      static char d[10][2]{};
      d[i][0] = static_cast<char>('0' + i);
      names[0x30 + i] = d[i];
    }
    for (int i = 0; i < 26; ++i) {
      static char a[26][2]{};
      a[i][0] = static_cast<char>('A' + i);
      names[0x41 + i] = a[i];
    }
    for (int i = 0; i < 12; ++i) {
      static char f[12][4]{};
      f[i][0] = 'F';
      if (i < 9) {
        f[i][1] = static_cast<char>('1' + i);
      } else {
        f[i][1] = '1';
        f[i][2] = static_cast<char>('0' + (i - 9));
      }
      names[0x70 + i] = f[i];
    }
    names[0xA0] = "LShift";
    names[0xA1] = "RShift";
    names[0xA2] = "LCtrl";
    names[0xA3] = "RCtrl";
    names[0xA4] = "LAlt";
    names[0xA5] = "RAlt";
    init = true;
  }
  if (k < 0 || k > 255)
    return "?";
  return names[k];
}

// widgets.cpp uses KeyNamesText[*k]
inline const char* KeyNamesText[256] = {
    "None", "LB", "RB", "?", "MB", "X1", "X2", "?", "Back", "Tab",
    "?",    "?",  "?",  "Enter","?", "?", "Shift","Ctrl","Alt","Pause",
    "Caps", "?",  "?",  "?",  "?",  "?",  "?",  "Esc", "?", "?",
    "?",    "?",  "Space","PgUp","PgDn","End","Home","Left","Up","Right",
    "Down", "?",  "?",  "?",  "PrtSc","Ins","Del","?", "0","1",
    "2",    "3",  "4",  "5",  "6",  "7",  "8",  "9",  "?", "?",
    "?",    "?",  "?",  "?",  "?",  "A",  "B",  "C",  "D", "E",
    "F",    "G",  "H",  "I",  "J",  "K",  "L",  "M",  "N", "O",
    "P",    "Q",  "R",  "S",  "T",  "U",  "V",  "W",  "X", "Y",
    "Z",    "LWin","RWin","?", "?", "Sleep","Num0","Num1","Num2","Num3",
    "Num4", "Num5","Num6","Num7","Num8","Num9","*","+","?", "-","."
};

// Ensure remaining indices are non-null when accessed — fill at runtime in ctor
struct KeyNamesPad {
  KeyNamesPad() {
    for (int i = 0; i < 256; ++i)
      if (!KeyNamesText[i])
        KeyNamesText[i] = "?";
    // F-keys
    static char fkeys[24][4]{};
    for (int i = 0; i < 24; ++i) {
      if (i < 9) {
        fkeys[i][0] = 'F';
        fkeys[i][1] = static_cast<char>('1' + i);
        fkeys[i][2] = 0;
      } else {
        fkeys[i][0] = 'F';
        fkeys[i][1] = static_cast<char>('0' + (i + 1) / 10);
        fkeys[i][2] = static_cast<char>('0' + (i + 1) % 10);
        fkeys[i][3] = 0;
      }
      KeyNamesText[0x70 + i] = fkeys[i];
    }
    KeyNamesText[0xA0] = "LShift";
    KeyNamesText[0xA1] = "RShift";
    KeyNamesText[0xA2] = "LCtrl";
    KeyNamesText[0xA3] = "RCtrl";
    KeyNamesText[0xA4] = "LAlt";
    KeyNamesText[0xA5] = "RAlt";
  }
};
inline KeyNamesPad g_keyNamesPad{};

inline int KeyCodes[] = {
    0x01, 0x02, 0x04, 0x05, 0x06, 0x08, 0x09, 0x0D, 0x10, 0x11, 0x12, 0x14, 0x1B,
    0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26, 0x27, 0x28, 0x2D, 0x2E,
    0x30, 0x31, 0x32, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39,
    0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4D,
    0x4E, 0x4F, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A,
    0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x70, 0x71, 0x72, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x7B,
    0xA0, 0xA1, 0xA2, 0xA3, 0xA4, 0xA5
};
