#pragma once

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>

namespace nixiesync {

struct ZonePeriod {
  uint32_t start_utc;
  int32_t offset_seconds;
  const char *abbreviation;
};
struct ZoneEntry {
  const char *name;
  const ZonePeriod *rules;
  uint16_t count;
};
struct SavedZone { char name[64]{}; };
extern const ZoneEntry zones[];
extern const size_t zone_count;
// Initialised once, on the ESPHome loop. The worker reads immutable flash data.
inline std::atomic<const ZoneEntry *> clock_zone{nullptr};

inline const ZoneEntry *find_zone(const char *name) {
  if (!name || !*name) return nullptr;
  const auto *end = zones + zone_count;
  const auto *it = std::lower_bound(zones, end, name,
      [](const ZoneEntry &z, const char *s) { return strcmp(z.name, s) < 0; });
  return it != end && !strcmp(it->name, name) ? it : nullptr;
}

inline const ZonePeriod *zone_at(time_t utc) {
  const auto *zone = clock_zone.load();
  if (!zone || utc < 0 || utc > UINT32_MAX) return nullptr;
  const auto *next = std::upper_bound(zone->rules, zone->rules + zone->count, utc,
      [](time_t when, const ZonePeriod &p) { return when < p.start_utc; });
  return next == zone->rules ? nullptr : next - 1;
}

struct Protocol {
  enum { NIX_FRAME = 64, NIX_INFO = 0x10, NIX_READ = 0x02, NIX_SET = 0x01 };
  // A valid rejection means the clock processed the packet as an error.
  // A missing or damaged reply leaves the outcome of a write unknown.
  static const char *rejection(uint8_t code) {
    switch (code) {
      case 1: return "Clock rejected the checksum.";
      case 2: return "Command not supported by this clock.";
      case 3: return "Clock rejected the parameters.";
      case 4: return "Clock reported a hardware or transfer error.";
      case 5: return "Clock rejected the flash address.";
      case 6: return "Clock busy.";
      default: return "Clock rejected the command.";
    }
  }
  static bool save_error(const uint8_t *ack) {
    // An erase alone does not indicate failure.
    return (ack[3] & 0x0e) != 0;
  }
  static bool reply_matches(const uint8_t *request, const uint8_t *reply) {
    if (reply[0] != request[0]) return false;
    // Timer replies carry the counter here. Some time-only acknowledgements
    // use the original time/set command's zero subcommand.
    return request[0] == 0x20 || reply[1] == request[1] ||
           (request[0] == NIX_SET && request[1] == 1 && reply[1] == 0);
  }
  struct DisplayStatus {
    bool known = false, awake = false, blanked = false, throttled = false;

    void observe(const uint8_t *info) {
      const uint8_t supply = info[8];
      const bool disabled = supply & 0x81;  // Timer or disabled supply.
      known = disabled || !(supply & 0x60);  // Ignore start-up transients.
      awake = known && !disabled;
      blanked = (info[44] & 0x3f) == 0x3f;  // All six digits, excluding colons.
      throttled = info[45] != 0;
    }
  };
  static uint16_t packet_crc(const uint8_t *data)
  {
      uint16_t crc = 0xffff;
      for (unsigned i = 0; i < 62; ++i) {
          crc ^= (uint16_t)data[i] << 8;
          for (unsigned bit = 0; bit < 8; ++bit) {
              crc = (uint16_t)((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
          }
      }
      return crc;
  }

  static void finish(uint8_t *frame)
  {
      uint16_t crc = packet_crc(frame);
      frame[62] = crc >> 8;
      frame[63] = (uint8_t)crc;
  }

  static bool nix_valid_packet(const uint8_t *frame)
  {
      return packet_crc(frame) == (uint16_t)((frame[62] << 8) | frame[63]);
  }

  static void nix_read_packet(uint8_t *out, uint8_t op)
  {
      memset(out, 0, NIX_FRAME);
      out[0] = op;
      finish(out);
  }

  static bool nix_application(const uint8_t *frame)
  {
      return nix_valid_packet(frame) && frame[0] == NIX_INFO && frame[2] == 3 && frame[48] == 0;
  }

  static bool nix_local_time(time_t utc, struct tm *local)
  {
      const auto *period = zone_at(utc);
      if (!period) return false;
      const time_t wall = utc + period->offset_seconds;
      return gmtime_r(&wall, local) && local->tm_year >= 120 && local->tm_year <= 199;
  }

  static void encode_fields(uint8_t *fields, const struct tm *local)
  {
      fields[0] = local->tm_hour;
      fields[1] = local->tm_min;
      fields[2] = local->tm_sec;
      fields[3] = local->tm_year - 100;
      fields[4] = local->tm_mon + 1;
      fields[5] = local->tm_mday;
      fields[6] = local->tm_wday;
  }

  static bool nix_time_packet(uint8_t *out, const uint8_t *settings, time_t utc)
  {
      struct tm local;
      if (!nix_valid_packet(settings) || settings[0] != NIX_READ || !nix_local_time(utc, &local))
          return false;
      memset(out, 0, NIX_FRAME);
      out[0] = NIX_SET;
      out[1] = 1;  // Set RTC only.
      encode_fields(out + 2, &local);
      memcpy(out + 9, settings + 9, 7);
      finish(out);
      return true;
  }

  static bool nix_matches_time(const uint8_t *frame, time_t utc)
  {
      uint8_t expected[7];
      struct tm local;
      if (!nix_valid_packet(frame) || frame[0] != NIX_READ || !nix_local_time(utc, &local))
          return false;
      encode_fields(expected, &local);
      return memcmp(expected, frame + 2, sizeof(expected)) == 0;
  }

  static bool nix_options_match(const uint8_t *before, const uint8_t *after)
  {
      return memcmp(before + 9, after + 9, 7) == 0;
  }

  static uint16_t word(const uint8_t *p) { return (uint16_t(p[0]) << 8) | p[1]; }
  static uint32_t be32(const uint8_t *p)
  {
      return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
  }
  static void put32(uint8_t *p, uint32_t x)
  {
      p[0] = x >> 24; p[1] = x >> 16; p[2] = x >> 8; p[3] = x;
  }
  static int64_t timestamp_us(const uint8_t *p)
  {
      uint32_t hi = be32(p), lo = be32(p + 4);
      if (!hi && !lo) return -1;
      int64_t seconds = (int64_t)hi - 2208988800LL;
      if (seconds < 1577836800LL) seconds += 4294967296LL; // 2036 NTP era rollover.
      if (seconds >= 4102444800LL) return -1;              // Clock represents years through 2099.
      return seconds * 1000000 + (((uint64_t)lo * 1000000) >> 32);
  }
  static void ntp_request(uint8_t *request, int64_t unix_us, uint32_t random)
  {
      memset(request, 0, 48);
      request[0] = (4u << 3) | 3u;  // NTPv4, client.
      request[2] = 6;
      int64_t seconds = unix_us / 1000000;
      uint32_t fraction = ((uint64_t)(unix_us % 1000000) << 32) / 1000000;
      if (seconds < 1577836800LL) {
          // On a cold start use a plausible era and a unique originate cookie.
          seconds = 1767225600LL + seconds;
          fraction = random;
      } else {
          fraction = (fraction & ~255u) | (random & 255u);
      }
      put32(request + 40, (uint32_t)(seconds + 2208988800LL));
      put32(request + 44, fraction);
  }
  static bool ntp_sample(const uint8_t *request, const uint8_t *reply, size_t len, int64_t rtt_us, int64_t *utc_us)
  {
      if (len < 48 || rtt_us < 0 || rtt_us > 5000000) return false;
      unsigned ver = (reply[0] >> 3) & 7u;
      if ((reply[0] >> 6) == 3 || (reply[0] & 7u) != 4 || (ver != 3 && ver != 4) ||
          reply[1] == 0 || reply[1] > 15 || memcmp(request + 40, reply + 24, 8) != 0) return false;
      int64_t rx = timestamp_us(reply + 32), tx = timestamp_us(reply + 40);
      if (rx < 0 || tx < rx || tx - rx > rtt_us + 2000) return false;
      int64_t network_us = rtt_us - (tx - rx);
      *utc_us = tx + (network_us > 0 ? network_us / 2 : 0);
      return true;
  }
};

}  // namespace nixiesync
