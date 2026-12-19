#pragma once

#include "clock_display.h"

namespace nixiesync {

// The NIX6 owns the weekly display schedule. This editor never runs a timer
// on the S3 and never issues a live display, countdown or time-setting command.
struct OnOffTimer : Protocol {
  static constexpr unsigned COUNT = 7 * 2 * 2;  // Sun..Sat, A on/off, B on/off
  static constexpr unsigned UNSET = 96;
  static constexpr size_t WIDTH = 1 + 2 * COUNT;

  struct Week {
    uint8_t resume = 0, slots[COUNT]{};

    bool operator==(const Week &other) const {
      return resume == other.resume && !memcmp(slots, other.slots, COUNT);
    }
    // The browser sends a power option and two decimal digits per quarter-hour.
    bool parse(const char *s) {
      if (*s != '0' && *s != '1') return false;
      resume = *s++ - '0';
      for (auto &slot : slots) {
        if (s[0]<'0' || s[0]>'9' || s[1]<'0' || s[1]>'9') return false;
        slot = 10*(s[0]-'0') + s[1]-'0';
        if (slot > UNSET) return false;
        s += 2;
      }
      return true;
    }
    void format(char *s) const {
      *s++ = '0' + resume;
      for (auto slot : slots) {
        *s++ = '0' + slot/10;
        *s++ = '0' + slot%10;
      }
      *s = 0;
    }
    bool valid_edit(const Week &old) const {
      for (unsigned i=0; i<COUNT; i+=2) {
        const auto on = slots[i], off = slots[i+1];
        // Preserve unusual existing pairs verbatim when editing another day.
        if (on == old.slots[i] && off == old.slots[i+1]) continue;
        if (on == UNSET && off == UNSET) continue;
        if (on >= UNSET || off >= UNSET || on == off) return false;
      }
      return true;
    }
  };

  struct Command {
    char action = 0;
    uint32_t id = 0, session = 0;
    Week expected{}, desired{};

    bool parse(const char *s) {
      const size_t n = strlen(s);
      if (n < 10 || s[0] != 'W' || !FormatRequest::hex8(s+2,id)) return false;
      action = s[1];
      if (action == 'R') return n == 10;
      return action == 'A' && n == 18 + 2*WIDTH && FormatRequest::hex8(s+10,session) &&
             expected.parse(s+18) && desired.parse(s+18+WIDTH) && desired.valid_edit(expected);
    }
  };

  // The timer packs the hour and quarter separately. Night mode uses a
  // different encoding. Midnight is valid and distinct from disabled.
  static uint8_t pack(unsigned slot) {
    return slot == UNSET ? 0xff : ((slot / 4) << 3) | (slot % 4);
  }
  struct Snapshot {
    Week week{};
    uint8_t shared = 0, options[7]{};

    template<class USB> bool read(USB &bus) {
      uint8_t p[NIX_FRAME];
      if (bus.gone || !bus.read_command(NIX_READ,p) || p[0]!=NIX_READ || p[1] || !nix_valid_packet(p)) return false;
      memcpy(options,p+9,7);
      if (bus.gone || !bus.read_command(5,p) || p[0]!=5 || p[1] || !nix_valid_packet(p)) return false;
      for (unsigned i=0; i<COUNT; ++i) {
        const unsigned v = p[2+i];
        if (v != 0xff && ((v & 4) || (v >> 3) > 23)) return false;
        week.slots[i] = v == 0xff ? UNSET : (v >> 3)*4 + (v & 3);
      }
      shared = p[32] & 0x7f;
      week.resume = p[32] >> 7;
      return true;
    }
    bool unexpected(const Snapshot &before, const Week &target) const {
      if (shared != before.shared) return true;
      const bool power_edit = before.week.resume != target.resume;
      if (!power_edit && week.resume != target.resume) return true;
      for (unsigned i=0; i<7; ++i) {
        const uint8_t mask = i==5 && power_edit ? 0x7f : 0xff;
        if ((options[i] ^ before.options[i]) & mask) return true;
      }
      for (unsigned i=0; i<COUNT; ++i)
        if (before.week.slots[i] == target.slots[i] && week.slots[i] != target.slots[i]) return true;
      return false;
    }
  };

  struct State {
    Week current{};
    uint32_t id = 0;
    bool known = false, ok = false;
    const char *message = "";

    void format(char *out, size_t size, unsigned session) const {
      char values[WIDTH+1]{};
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
    template<class USB> bool read(USB &bus, Snapshot &data) {
      known = data.read(bus);
      if (known) current = data.week;
      return known;
    }
    template<class USB> bool execute(USB &bus, const Command &cmd, unsigned session,
                                     bool &blocked, uint32_t &last_write) {
      *this = State{};
      id = cmd.id;
      if (cmd.action != 'R' && (cmd.action != 'A' || cmd.session != session))
        return result(false,"Clock connection changed. Read the schedule again.");
      Snapshot before;
      if (!read(bus,before)) return result(false,"Could not read the schedule. No changes sent.");
      if (cmd.action == 'R') return result(true,"");
      if (blocked) return result(false,"Clock writes are paused.");
      if (!(current == cmd.expected))
        return result(false,"Schedule changed on the clock. Review the refreshed values.");
      const Week &target = cmd.desired;
      if (current == target) return result(true,"Schedule already matches.");
      if (last_write == id) return result(false,"Duplicate request ignored. Review the schedule.");

      uint8_t tx[NIX_FRAME]{}, reply[NIX_FRAME];
      tx[0] = 4;
      for (unsigned i=0; i<COUNT; ++i) tx[2+i] = pack(target.slots[i]);
      // Keep USB sleep/wake, anti-poisoning and autoscaling from the fresh read.
      tx[32] = before.shared | (target.resume << 7);
      finish(tx);
      last_write = id;
      const bool ack = bus.exchange(tx,reply);
      const uint8_t rejected = bus.rejected;
      // Even a failed transfer may have reached flash. Only read from here.
      Snapshot after;
      if (!read(bus,after))
        return result(false,"Readback unavailable. Read again to check what was saved.");
      if (after.unexpected(before,target)) {
        blocked = true;
        return result(false,"Other settings changed. Clock writes paused.");
      }
      if (rejected) return result(false,rejection(rejected));
      if (!ack) return result(false,"No confirmed reply. Review the current schedule.");
      if (reply[3] > 1) return result(false,"Clock reported a settings save error.");
      if (reply[2] != 1) return result(false,"Save not confirmed. Review the current schedule.");
      if (!(current == target)) return result(false,"Readback differs. Review the current schedule.");
      return result(true,"Schedule saved and verified.");
    }
  };
};

}  // namespace nixiesync
