#pragma once
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "../Utils/Keys.h"
#include "../Utils/KeyGesture.h"
#include "../Utils/DebuggingFuncs.h"

// resound_SA.ini created next to .asi if missing
class ResoundConfig
{
public:

    // button_* value: takes one decimal code or a combo modifier+button
    // keyboard uses Windows VK; mouse uses 2000 plus rs code from Keys.h
    // mouse wheel handles scroll buttons only
    struct ButtonBinding {
        int modifier = 0;   // 0 = no modifier
        int button = 0;

        static ButtonBinding Parse(const std::string& s, ButtonBinding fallback, const char* what) {
            ButtonBinding b;
            size_t plus = s.find('+');
            bool ok = true;
            if (plus != std::string::npos) {
                b.modifier = std::atoi(s.substr(0, plus).c_str());
                b.button = std::atoi(s.substr(plus + 1).c_str());
                ok = b.modifier > 0 && b.button > 0 && b.modifier != b.button;
            }
            else {
                b.button = std::atoi(s.c_str());
                ok = b.button > 0;
            }
            if (ok) ok = b.modifier <= 2007 && b.button <= 2007;
            if (!ok) {
                DebuggingFuncs::logMessage(std::string("resound_SA.ini: bad value for ") + what + " ('" + s + "'), default kept");
                return fallback;
            }
            return b;
        }

        // Letters/digits use standardKeys by VK index directly.
        // Special keys reside in named CPad fields behind rs codes (1000+).
        // This single translation ensures INI speaks plain VK everywhere.
        static int ToKeyStateCode(int code) {
            if (code > MOUSE_CUSTOM_OFFSET) return code;
            switch (code) {
            case 8:   return rsBACKSP;
            case 9:   return rsTAB;
            case 13:  return rsENTER;
            case 19:  return rsPAUSE;
            case 20:  return rsCAPSLK;
            case 27:  return rsESC;
            case 33:  return rsPGUP;
            case 34:  return rsPGDN;
            case 35:  return rsEND;
            case 36:  return rsHOME;
            case 37:  return rsLEFT;
            case 38:  return rsUP;
            case 39:  return rsRIGHT;
            case 40:  return rsDOWN;
            case 45:  return rsINS;
            case 46:  return rsDEL;
            case 144: return rsNUMLOCK;
            case 145: return rsSCROLL;
            case 160: return rsLSHIFT;
            case 161: return rsRSHIFT;
            case 162: return rsLCTRL;
            case 163: return rsRCTRL;
            case 164: return rsLALT;
            case 165: return rsRALT;
            default: break;
            }
            if (code >= 112 && code <= 123) return rsF1 + (code - 112);   // F1..F12
            return code;
        }

        // held state of the whole combo, game thread (CPad via Keys.h)
        bool Held() const {
            if (!button || !Keys::GetKeyDown(ToKeyStateCode(button))) return false;
            return !modifier || Keys::GetKeyDown(ToKeyStateCode(modifier));
        }

        // rising edge of the button while the modifier (if any) is held, game thread
        bool Fired() const {
            if (!button || !Keys::GetKeyJustDown(ToKeyStateCode(button))) return false;
            return !modifier || Keys::GetKeyDown(ToKeyStateCode(modifier));
        }

        // Held state for foreign threads (cassette player poll): Use GetAsyncKeyState
        // Read CPad mouse flags; this bool next to game writes is benign
        bool HeldAsync() const {
            if (!button || !DownAsync(button)) return false;
            return !modifier || DownAsync(modifier);
        }

        std::string Name() const {
            std::string s;
            if (modifier) s = Name(modifier) + "+";
            return s + Name(button);
        }

        // short in-game friendly name for hint texts
        static std::string Name(int code) {
            if (code > MOUSE_CUSTOM_OFFSET) {
                switch (code - MOUSE_CUSTOM_OFFSET) {
                case rsMOUSELEFTBUTTON:   return "LMB";
                case rsMOUSEMIDDLEBUTTON: return "MMB";
                case rsMOUSERIGHTBUTTON:  return "RMB";
                case rsMOUSEWHEELUPBUTTON:   return "Wheel Up";
                case rsMOUSEWHEELDOWNBUTTON: return "Wheel Down";
                case rsMOUSEX1BUTTON: return "Mouse 4";
                case rsMOUSEX2BUTTON: return "Mouse 5";
                }
                return "";
            }
            if ((code >= 65 && code <= 90) || (code >= 48 && code <= 57))
                return std::string(1, (char)code);
            if (code >= 96 && code <= 105) return "Num " + std::to_string(code - 96);
            if (code >= 112 && code <= 123) return "F" + std::to_string(code - 111);
            switch (code) {
            case 8:   return "Backspace";
            case 9:   return "Tab";
            case 13:  return "Enter";
            case 16:  return "Shift";
            case 17:  return "Ctrl";
            case 18:  return "Alt";
            case 19:  return "Pause";
            case 20:  return "Caps Lock";
            case 27:  return "Esc";
            case 32:  return "Space";
            case 33:  return "PgUp";
            case 34:  return "PgDn";
            case 35:  return "End";
            case 36:  return "Home";
            case 37:  return "Left";
            case 38:  return "Up";
            case 39:  return "Right";
            case 40:  return "Down";
            case 45:  return "Insert";
            case 46:  return "Delete";
            case 160: return "LShift";
            case 161: return "RShift";
            case 162: return "LCtrl";
            case 163: return "RCtrl";
            case 164: return "LAlt";
            case 165: return "RAlt";
            default: break;
            }
            char buf[16];
            std::snprintf(buf, sizeof(buf), "%d", code);
            return buf;
        }

    private:

        static bool DownAsync(int code) {
            if (code > MOUSE_CUSTOM_OFFSET) return MouseDownAsync(code - MOUSE_CUSTOM_OFFSET);
            if (code <= 0 || code >= 255) return false;
            return (GetAsyncKeyState(code) & 0x8000) != 0;
        }

        // Wheel flags are per-frame events (no held state)
        static bool MouseDownAsync(int rsMouse) {
            switch (rsMouse) {
            case rsMOUSELEFTBUTTON:   return CPad::NewMouseControllerState.lmb;
            case rsMOUSEMIDDLEBUTTON: return CPad::NewMouseControllerState.mmb;
            case rsMOUSERIGHTBUTTON:  return CPad::NewMouseControllerState.rmb;
            case rsMOUSEX1BUTTON:     return CPad::NewMouseControllerState.bmx1;
            case rsMOUSEX2BUTTON:     return CPad::NewMouseControllerState.bmx2;
            default: return false;
            }
        }
    };

    struct ColorPreset {
        std::string name;
        int r = 255, g = 255, b = 255, a = 255;
    };

    // one struct per ini section: the config reads like the file it came from
    struct General {
        bool textHints = true;
        int hintsShownCount = 0;     // written back by the mod
        int intervalDoublePress = 350;
        int intervalLongPress = 600;
    };

    struct Wheel {
        KeyGesture::Mode mode = KeyGesture::Mode::Hold;
        ButtonBinding openWheel { 0, 9 };
        ButtonBinding switchColor { 0, 88 };
        ButtonBinding scrollUp { 0, 2004 };
        ButtonBinding scrollDown { 0, 2005 };
        std::string colorName = "trevor";       // active preset from [COLORS]
    };

    struct Radio {
        ButtonBinding toggleRadioOff { 0, 88 };
    };

    struct Cassette {
        KeyGesture::Mode mode = KeyGesture::Mode::Press;
        ButtonBinding show { 32, 67 };
        int doubleInterval = 700;    // [CASSETTE] override, doubles as the legacy double-C window
        ButtonBinding prev { 0, 45 };
        ButtonBinding play { 0, 35 };
        ButtonBinding next { 0, 33 };
        ButtonBinding ff { 0, 34 };
        ButtonBinding rewind { 0, 46 };
    };

    struct Colors {
        std::vector<ColorPreset> presets;
        int activeIndex = 0;
    };

    static inline General general;
    static inline Wheel wheel;
    static inline Radio radio;
    static inline Cassette cassette;
    static inline Colors colors;

    static void Load() {
        char iniPath[MAX_PATH];
        if (!BuildIniPath(iniPath)) return;   // no path: work on defaults

        if (GetFileAttributesA(iniPath) == INVALID_FILE_ATTRIBUTES)
            WriteDefaultIni(iniPath);

        general.textHints = GetPrivateProfileIntA("GENERAL", "text_hints", 1, iniPath) != 0;
        general.hintsShownCount = GetPrivateProfileIntA("GENERAL", "hints_shown_count", 0, iniPath);
        // counter >= hints budget: silence chosen, keep it
        if (general.hintsShownCount < 0) general.hintsShownCount = 0;
        if (general.hintsShownCount > 7) general.hintsShownCount = 7;
        general.intervalDoublePress = ReadInterval(iniPath, "GENERAL", "interval_double_press", general.intervalDoublePress);
        general.intervalLongPress = ReadInterval(iniPath, "GENERAL", "interval_long_press", general.intervalLongPress);

        wheel.mode = ReadMode(iniPath, "WHEEL", wheel.mode);
        wheel.openWheel = ReadBinding(iniPath, "WHEEL", "button_open_wheel", wheel.openWheel);
        wheel.switchColor = ReadBinding(iniPath, "WHEEL", "button_switch_color", wheel.switchColor);
        wheel.scrollUp = ReadBinding(iniPath, "WHEEL", "button_scroll_up", wheel.scrollUp);
        wheel.scrollDown = ReadBinding(iniPath, "WHEEL", "button_scroll_down", wheel.scrollDown);
        wheel.colorName = ReadString(iniPath, "WHEEL", "color", wheel.colorName);

        radio.toggleRadioOff = ReadBinding(iniPath, "RADIO", "button_toggle_radio_off", radio.toggleRadioOff);

        cassette.mode = ReadMode(iniPath, "CASSETTE", cassette.mode);
        cassette.show = ReadBinding(iniPath, "CASSETTE", "button_show", cassette.show);
        cassette.doubleInterval = ReadInterval(iniPath, "CASSETTE", "interval_double_press", general.intervalDoublePress);
        cassette.prev = ReadBinding(iniPath, "CASSETTE", "button_prev", cassette.prev);
        cassette.play = ReadBinding(iniPath, "CASSETTE", "button_play", cassette.play);
        cassette.next = ReadBinding(iniPath, "CASSETTE", "button_next", cassette.next);
        cassette.ff = ReadBinding(iniPath, "CASSETTE", "button_ff", cassette.ff);
        cassette.rewind = ReadBinding(iniPath, "CASSETTE", "button_rewind", cassette.rewind);

        // the wheel is a per-frame event, hold/double/long on it would false-fire
        if (IsWheelCode(wheel.openWheel.button) || IsWheelCode(wheel.openWheel.modifier)) {
            wheel.openWheel = { 0, 9 };
            DebuggingFuncs::logMessage("resound_SA.ini: mouse wheel is not allowed in button_open_wheel, default kept");
        }
        if (IsWheelCode(cassette.show.button) || IsWheelCode(cassette.show.modifier)) {
            cassette.show = { 162, 67 };
            DebuggingFuncs::logMessage("resound_SA.ini: mouse wheel is not allowed in button_show, default kept");
        }

        LoadColors(iniPath);
    }

    static const ColorPreset& WheelSelectorColor() {
        return colors.presets.empty() ? builtinColor : colors.presets[colors.activeIndex];
    }

    // next preset in [COLORS], wrapped, with the choice written back so it survives a restart
    static std::string CycleColor() {
        if (colors.presets.empty()) return "";
        colors.activeIndex = (colors.activeIndex + 1) % (int)colors.presets.size();
        wheel.colorName = colors.presets[colors.activeIndex].name;
        StoreColor();
        return wheel.colorName;
    }

    static void StoreColor() {
        char iniPath[MAX_PATH];
        if (!BuildIniPath(iniPath)) return;
        WritePrivateProfileStringA("WHEEL", "color", colors.presets[colors.activeIndex].name.c_str(), iniPath);
    }

    static void StoreHintsShownCount() {
        char iniPath[MAX_PATH];
        if (!BuildIniPath(iniPath)) return;
        char v[16];
        std::snprintf(v, sizeof(v), "%d", general.hintsShownCount);
        WritePrivateProfileStringA("GENERAL", "hints_shown_count", v, iniPath);
    }

private:

    // Load: wheel needs tint before running
    static inline ColorPreset builtinColor { "trevor", 255, 163, 87, 255 };

    static bool IsWheelCode(int code) {
        return code == MOUSE_CUSTOM_OFFSET + rsMOUSEWHEELUPBUTTON
            || code == MOUSE_CUSTOM_OFFSET + rsMOUSEWHEELDOWNBUTTON;
    }

    static int ReadInterval(const char* iniPath, const char* section, const char* key, int fallback) {
        int v = GetPrivateProfileIntA(section, key, -1, iniPath);
        if (v < 50 || v > 5000) return fallback;
        return v;
    }

    static std::string ReadString(const char* iniPath, const char* section, const char* key, const std::string& fallback) {
        char buf[128];
        GetPrivateProfileStringA(section, key, fallback.c_str(), buf, sizeof(buf), iniPath);
        return Trim(buf);
    }

    static ButtonBinding ReadBinding(const char* iniPath, const char* section, const char* key, ButtonBinding fallback) {
        char buf[64];
        GetPrivateProfileStringA(section, key, "", buf, sizeof(buf), iniPath);
        std::string s = Trim(buf);
        if (s.empty()) return fallback;
        return ButtonBinding::Parse(s, fallback, key);
    }

    static KeyGesture::Mode ReadMode(const char* iniPath, const char* section, KeyGesture::Mode fallback) {
        char buf[32];
        GetPrivateProfileStringA(section, "mode", "", buf, sizeof(buf), iniPath);
        std::string s = Trim(buf);
        if (s == "hold") return KeyGesture::Mode::Hold;
        if (s == "press") return KeyGesture::Mode::Press;
        if (s == "double") return KeyGesture::Mode::DoublePress;
        if (s == "long") return KeyGesture::Mode::LongPress;
        if (!s.empty())
            DebuggingFuncs::logMessage(std::string("resound_SA.ini: unknown mode '") + s + "' in [" + section + "], default kept");
        return fallback;
    }

    static void LoadColors(const char* iniPath) {
        colors.presets.clear();

        // GetPrivateProfileSectionA limits section size at 16 KB
        char* buf = new char[16384];
        DWORD n = GetPrivateProfileSectionA("COLORS", buf, 16384, iniPath);

        for (char* p = buf; *p && p < buf + n; ) {
            char* next = p + std::strlen(p) + 1;
            char* eq = std::strchr(p, '=');
            if (eq) {
                *eq = '\0';
                ColorPreset c;
                c.name = Trim(p);
                if (!c.name.empty() && ParseRgb(Trim(eq + 1), c))
                    colors.presets.push_back(c);
            }
            p = next;
        }
        delete[] buf;

        // Hand-emptied [COLORS] falls back to a built-in preset; otherwise the wheel remains unpainted
        if (colors.presets.empty())
            colors.presets.push_back(builtinColor);

        colors.activeIndex = 0;
        for (size_t i = 0; i < colors.presets.size(); ++i) {
            if (colors.presets[i].name == wheel.colorName) {
                colors.activeIndex = (int)i;
                break;
            }
        }
        if (colors.activeIndex == 0 && !wheel.colorName.empty() && wheel.colorName != colors.presets[0].name)
            DebuggingFuncs::logMessage("resound_SA.ini: color '" + wheel.colorName + "' not found in [COLORS], using '" + colors.presets[0].name + "'");
    }

    // ParseRgb accepts "R,G,B" or "R,G,B,A". Components are clamped 0..255. Non-numeric lines are rejected whole.
    static bool ParseRgb(const std::string& s, ColorPreset& c) {
        int v[4] = { -1, -1, -1, 255 };
        int idx = 0;
        size_t start = 0;
        while (idx < 4 && start <= s.size()) {
            size_t comma = s.find(',', start);
            std::string part = TrimStr(s.substr(start, comma == std::string::npos ? std::string::npos : comma - start));
            if (!Numeric(part)) return false;
            v[idx] = std::atoi(part.c_str());
            idx++;
            if (comma == std::string::npos) break;
            start = comma + 1;
        }
        if (idx < 3) return false;
        for (int& x : v) {
            if (x < 0) x = 0;
            if (x > 255) x = 255;
        }
        c.r = v[0]; c.g = v[1]; c.b = v[2]; c.a = v[3];
        return true;
    }

    static bool Numeric(const std::string& p) {
        if (p.empty()) return false;
        size_t i = (p[0] == '-' || p[0] == '+') ? 1 : 0;
        if (i >= p.size()) return false;
        for (size_t j = i; j < p.size(); ++j)
            if (p[j] < '0' || p[j] > '9') return false;
        return true;
    }

    static std::string TrimStr(const std::string& t) {
        size_t b = t.find_first_not_of(" \t");
        size_t e = t.find_last_not_of(" \t");
        return b == std::string::npos ? "" : t.substr(b, e - b + 1);
    }

    // GetPrivateProfileStringA leaves inline ; comments in the value; trim here
    static std::string Trim(const char* s) {
        std::string t(s);
        size_t cut = t.find(';');
        if (cut != std::string::npos) t.resize(cut);
        size_t b = t.find_first_not_of(" \t");
        size_t e = t.find_last_not_of(" \t");
        return b == std::string::npos ? "" : t.substr(b, e - b + 1);
    }

    // the ini sits next to the .asi scripts; not next to gta_sa.exe
    static bool BuildIniPath(char* out) {
        HMODULE hMod = nullptr;
        if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                reinterpret_cast<LPCSTR>(&Load), &hMod))
            return false;

        char dllPath[MAX_PATH];
        if (!GetModuleFileNameA(hMod, dllPath, MAX_PATH)) return false;

        char* slash = std::strrchr(dllPath, '\\');
        if (!slash) return false;
        *(slash + 1) = '\0';

        std::snprintf(out, MAX_PATH, "%s%s", dllPath, "resound_SA.ini");
        return true;
    }

    static void WriteDefaultIni(const char* path) {
        FILE* f = std::fopen(path, "wb");
        if (!f) return;
        std::fprintf(f,
            "; resound-SA plugin settings\n"
            "; button_* = button code: keyboard = decimal Windows VK (9=TAB, 32=SPACE, 67=C, 88=X, 45=INSERT),\n"
            ";            mouse = 2000 + code: 2001=LMB, 2002=MMB, 2003=RMB, 2004=wheel up,\n"
            ";            2005=wheel down, 2006/2007=side buttons; the wheel only for scroll buttons;\n"
            ";            a combo \"modifier+button\" is allowed for any button_* (162+9 = Ctrl+TAB)\n"
            "; interval_* = milliseconds; defaults live in [GENERAL], a feature section may override them\n"
            "; mode: hold = active while held, press = fire on press, double = double press within\n"
            ";       interval_double_press, long = hold for interval_long_press\n"
            "\n"
            "[GENERAL]\n"
            "text_hints = 1             ; 0 - disable all hints\n"
            "hints_shown_count = 0      ; how many wheel hints were shown already (written by the mod)\n"
            "interval_double_press = 350\n"
            "interval_long_press = 600\n"
            "\n"
            "[WHEEL]\n"
            "mode = hold               ; press | hold | double | long; hold = open while held, like GTA V\n"
            "button_open_wheel = 9     ; open the wheel while held (TAB); toggle on press instead = mode press\n"
            "button_switch_color = 88  ; next color preset while the wheel is open (X)\n"
            "button_scroll_up = 2004   ; station up (mouse wheel)\n"
            "button_scroll_down = 2005 ; station down (mouse wheel)\n"
            "color = trevor            ; active preset from [COLORS]\n"
            "\n"
            "[RADIO]\n"
            "button_toggle_radio_off = 88 ; toggle radio off/on, like GTA V (X); ignored while the wheel is open\n"
            "\n"
            "[CASSETTE]\n"
            "mode = press                ; press | hold | double | long (double = the legacy behavior)\n"
            "button_show = 32+67         ; open/close the cassette player (Space+C)\n"
            "interval_double_press = 700 ; override: also the legacy double-C hint detection window\n"
            "button_prev = 45            ; previous track (Insert)\n"
            "button_play = 35            ; play/pause (End)\n"
            "button_next = 33            ; next track (PageUp)\n"
            "button_ff = 34              ; fast forward (PageDown)\n"
            "button_rewind = 46          ; rewind (Delete)\n"
            "\n"
            "[COLORS]\n"
            "; wheel selector color presets, \"name = R,G,B\" or \"R,G,B,A\"; add your own lines\n"
            "orange = 255,133,85    ; mod's previous color (GTAV HUD_COLOUR_ORANGE)\n"
            "trevor = 255,163,87    ; Trevor selector tint in GTAV (HUD_COLOUR_TREVOR)\n"
            "michael = 101,180,212  ; HUD_COLOUR_MICHAEL\n"
            "franklin = 171,237,171 ; HUD_COLOUR_FRANKLIN\n"
            "online_red = 224,50,50 ; GTA Online wheel red (HUD_COLOUR_RED)\n");
        std::fclose(f);
    }
};
