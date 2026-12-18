#pragma once

#include "clock_display.h"

namespace nixiesync {

// One saved RGB colour and three packed (level, palette index) pairs.
// The dashboard uses two decimal digits per channel/level and one per index.
struct LedProfile {
  static constexpr size_t WIDTH = 15;
  uint8_t rgb[3]{}, screens[3]{};

  bool operator==(const LedProfile &other) const {
    return !memcmp(rgb,other.rgb,sizeof(rgb)) && !memcmp(screens,other.screens,sizeof(screens));
  }
  void format(char *out) const {
    const auto pair = [](char *s, unsigned n) {
      s[0] = '0' + n/10;
      s[1] = '0' + n%10;
    };
    for (unsigned i=0; i<3; ++i) {
      pair(out+2*i,rgb[i]);
      out[6+3*i] = '0' + (screens[i] & 7);
      pair(out+7+3*i,screens[i] >> 3);
    }
    out[WIDTH] = 0;
  }
  bool parse(const char *s) {
    for (size_t i=0; i<WIDTH; ++i)
      if (s[i]<'0' || s[i]>'9') return false;
    const auto pair = [](const char *p) { return 10*(p[0]-'0') + p[1]-'0'; };
    for (unsigned i=0; i<3; ++i) {
      const int channel = pair(s+2*i), index = s[6+3*i]-'0', level = pair(s+7+3*i);
      if (channel>31 || index>7 || level>31) return false;
      rgb[i] = channel;
      screens[i] = (level << 3) | index;
    }
    return true;
  }
};

// Night mode and LED profiles share a USB command. Read the raw protected
// fields too, so either editor can detect an unintended change by the clock.
struct LightingSnapshot : Protocol {
  uint8_t options[7]{}, levels = 0, misc = 0, led_options = 0;
  LedProfile profile{};

  template<class USB> bool read(USB &bus) {
    uint8_t p[NIX_FRAME];
    if (bus.gone || !bus.read_command(NIX_READ,p) || p[0]!=NIX_READ || p[1] || !nix_valid_packet(p)) return false;
    memcpy(options,p+9,7);
    if (bus.gone || !bus.read_command(9,p) || p[0]!=9 || p[1] || !nix_valid_packet(p)) return false;
    if ((p[2] | p[3] | p[4]) > 31) return false;
    profile.rgb[0] = p[3];
    profile.rgb[1] = p[2];
    profile.rgb[2] = p[4];
    memcpy(profile.screens,p+6,3);
    levels = p[10];
    misc = p[13];
    led_options = p[16];
    return true;
  }
  bool protected_changed(const LightingSnapshot &before, const LedProfile &wanted) const {
    if (memcmp(options,before.options,7) || levels!=before.levels ||
        misc!=before.misc || led_options!=before.led_options) return true;
    // A partial save may leave an edited field at its old value. A change to
    // an unedited channel, palette index or brightness is a separate fault.
    for (unsigned i=0; i<3; ++i) {
      if (before.profile.rgb[i]==wanted.rgb[i] && profile.rgb[i]!=wanted.rgb[i]) return true;
      for (unsigned mask : {7u,248u}) {
        if (!((before.profile.screens[i]^wanted.screens[i]) & mask) &&
            ((profile.screens[i]^wanted.screens[i]) & mask)) return true;
      }
    }
    return false;
  }
};

struct LedColours : Protocol {
  struct Command {
    char action = 0;
    uint32_t id = 0, session = 0;
    LedProfile expected{}, desired{};
    bool parse(const char *s) {
      const size_t n = strlen(s);
      if (n<10 || s[0]!='L' || !FormatRequest::hex8(s+2,id)) return false;
      action = s[1];
      if (action=='R') return n==10;
      return action=='A' && n==18+2*LedProfile::WIDTH && FormatRequest::hex8(s+10,session) &&
             expected.parse(s+18) && desired.parse(s+18+LedProfile::WIDTH);
    }
  };

  struct State {
    LedProfile current{};
    uint32_t id = 0;
    bool known = false, ok = false;
    const char *message = "";

    void format(char *out, size_t size, unsigned session) const {
      char values[LedProfile::WIDTH+1]{};
      if (known) current.format(values);
      const int n = snprintf(out,size,
        R"({"id":"%08x","session":"%08x","values":"%s","ok":%d,"message":"%s"})",
        unsigned(id),session,values,int(ok),message);
      if (size && (n<0 || size_t(n)>=size)) out[0] = 0;
    }
    bool result(bool success, const char *detail) {
      message = detail;
      ok = success;
      return success;
    }
    template<class USB> bool read(USB &bus, LightingSnapshot &s) {
      known = s.read(bus);
      if (known) current = s.profile;
      return known;
    }
    template<class USB> bool execute(USB &bus, const Command &cmd, unsigned session, bool &blocked,
                                     uint32_t &last_write, const uint8_t *manual) {
      *this = State{};
      id = cmd.id;
      if (cmd.action!='R' && (cmd.action!='A' || cmd.session!=session))
        return result(false,"Clock connection changed. Read the settings again.");
      LightingSnapshot before;
      if (!read(bus,before)) return result(false,"Could not read saved colours. No changes sent.");
      if (cmd.action=='R') return result(true,"");
      if (blocked) return result(false,"Clock writes are paused.");
      if (!(cmd.expected==current))
        return result(false,"Colours changed on the clock. Review the refreshed values.");
      const auto &target = cmd.desired;
      if (target==current) return result(true,"Colours already match.");
      if (last_write==id) return result(false,"Duplicate request ignored. Review the current values.");

      const bool custom = memcmp(target.rgb,current.rgb,3)!=0;
      const bool screens = memcmp(target.screens,current.screens,3)!=0;
      uint8_t tx[NIX_FRAME]{}, reply[NIX_FRAME];
      tx[0] = 8;
      if (custom) {
        tx[2] = target.rgb[1];
        tx[3] = target.rgb[0];
        tx[4] = target.rgb[2];
        tx[5] = 3;  // Save GRB without changing the live override.
      } else if (manual && !(before.led_options & 128)) {
        // Mode zero clears a temporary override. Keep even an explicit RGB off.
        memcpy(tx+2,manual,3);
        tx[5] = 1;
      }
      memcpy(tx+6,target.screens,3);
      tx[9] = screens ? 1 : 0;
      tx[16] = before.led_options;
      tx[19] = 255;  // No temporary tube level. All other save flags stay clear.
      finish(tx);

      // A lost reply can follow a successful flash write. Only read from here.
      last_write = id;
      const bool ack = bus.exchange(tx,reply);
      const uint8_t rejected = bus.rejected;
      LightingSnapshot after;
      if (!read(bus,after))
        return result(false,"Readback unavailable. Read again to check what was saved.");
      if (after.protected_changed(before,target)) {
        blocked = true;
        return result(false,"Other settings changed. Clock writes paused.");
      }
      if (rejected) return result(false,rejection(rejected));
      if (!ack) return result(false,"No confirmed reply. Review the current colours.");
      if (reply[3]>1) return result(false,"Clock reported a settings save error.");
      if (custom && screens) {
        const bool rgb_ok = !memcmp(current.rgb,target.rgb,3);
        const bool screens_ok = !memcmp(current.screens,target.screens,3);
        if (rgb_ok != screens_ok)
          return result(false,rgb_ok ? "Custom colour matches. Screen settings differ. Review the values."
                                     : "Screen settings match. Custom colour differs. Review the values.");
      }
      const unsigned required = (custom ? 1 : 0) | (screens ? 2 : 0);
      if ((reply[2] & required)!=required || (reply[2] & ~3))
        return result(false,"Save not fully confirmed. Review the current colours.");
      if (!(current==target)) return result(false,"Readback differs. Review the current colours.");
      return result(true,"LED colours saved and verified.");
    }
  };
};

}  // namespace nixiesync
