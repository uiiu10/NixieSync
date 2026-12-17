#pragma once

#include "controls.h"
#include <bitset>
#include <cstdio>

namespace nixiesync {

struct SyncCron {
  std::bitset<61> seconds;
  std::bitset<60> minutes;
  std::bitset<24> hours;
  std::bitset<32> month_days;
  std::bitset<13> months;
  std::bitset<8> weekdays;

  bool matches_minute(const tm &t) const {
    return minutes[t.tm_min] && hours[t.tm_hour] && month_days[t.tm_mday] &&
           months[t.tm_mon + 1] && weekdays[t.tm_wday + 1];
  }
};
extern const SyncCron sync_cron;

struct Plan : Controls {
  time_t checked_through = 0;  // UTC seconds, initialised by the first good NTP sample.
  time_t write_at = 0;
  bool ntp_due = true;
  bool blocked = false;
  uint8_t sync_options = 0, sync_save = 0;
  int retry_s = 15;
  int64_t next_query_ms = 0;

  bool trusted() const { return checked_through != 0; }
  void attached(time_t now) { if (trusted() && !write_at) write_at = now; }
  void force() { ntp_due = true; next_query_ms = 0; retry_s = 15; }

  void poll_cron(int64_t wall_us) {
    // Start NTP and the USB pre-read half a second ahead of the target edge.
    const time_t through = (wall_us + 500000) / 1000000;
    if (!trusted() || through <= checked_through) return;
    // A busy USB worker can skip seconds. Fold all elapsed matches into one write.
    for (time_t slot = through; slot > checked_through;) {
      tm local{};
      if (!nix_local_time(slot, &local)) break;
      if (!sync_cron.matches_minute(local)) {
        slot -= local.tm_sec + 1;
        continue;
      }
      if (sync_cron.seconds[local.tm_sec]) {
        ntp_due = true;
        if (!write_at) write_at = slot;
        break;
      }
      --slot;
    }
    checked_through = through;
  }
  void failed_query(int64_t ms) {
    next_query_ms = ms + retry_s * 1000LL;
    retry_s = retry_s < 450 ? 2 * retry_s : 900;
  }
  bool sampled(time_t now) {
    struct tm t{};
    if (!nix_local_time(now, &t)) return false;
    // Preserve a second already inspected in advance. Rebase on a clock step.
    if (checked_through != now + 1) checked_through = now;
    if (!write_at || write_at > now + 1) write_at = now;
    ntp_due = false;
    retry_s = 15;
    next_query_ms = 0;
    return true;
  }
  bool wants_write(time_t now) const {
    return !blocked && write_at && now >= write_at - 1;
  }
  int64_t edge_us(int64_t now_us) const {
    int64_t candidate = now_us / 1000000;
    if (now_us % 1000000 > 10000) ++candidate;
    if (candidate < write_at) candidate = write_at;
    return candidate * 1000000;
  }
  // Result is the exact second returned by the clock or zero on failure.
  time_t confirm(const uint8_t *before, const uint8_t *ack, const uint8_t *after,
                 int64_t sent_us, int64_t elapsed_us) {
    if (!nix_valid_packet(ack) || ack[0] != NIX_SET || ack[1] > 1 || !(ack[2] & 1) ||
        !nix_valid_packet(after) || after[0] != NIX_READ) return 0;
    if (!nix_options_match(before, after)) { blocked = true; return 0; }
    // Verify the RTC independently. Extra status flags deserve a warning,
    // never a second time write to resolve an ambiguous settings result.
    sync_options = ack[2] & 0x0e;
    sync_save = ack[3] & 0x0f;
    const time_t sent = sent_us / 1000000;
    int ticks = (sent_us % 1000000 + elapsed_us) / 1000000 + 1;
    for (int i = 0; i <= ticks && i <= 5; ++i) {
      if (nix_matches_time(after, sent + i)) {
        write_at = 0;
        checked_through = std::max(checked_through, sent + i);
        return sent + i;
      }
    }
    return 0;
  }
  static void stamp(time_t when, char *out, size_t capacity) {
    struct tm t{};
    if (!when || !nix_local_time(when, &t)) {
      snprintf(out, capacity, "Waiting for time");
      return;
    }
    char calendar[20];
    strftime(calendar, sizeof(calendar), "%Y-%m-%d %H:%M:%S", &t);
    snprintf(out, capacity, "%s %s", calendar, zone_at(when)->abbreviation);
  }
};

}  // namespace nixiesync
