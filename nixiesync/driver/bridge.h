#pragma once

#include "usb.h"
#include <atomic>
#include <esp_random.h>
#include <freertos/queue.h>
#include <lwip/netdb.h>
#include <lwip/sockets.h>

namespace nixiesync {

struct Bridge : Plan {
  struct State {
    bool connected = false;
    unsigned session = 0, sample_rev = 0, receipt = 0, ha_rev = 0, light_rev = 0;
    unsigned period_ms = 15000;
    DisplayStatus power{};
    DeviceDetails details{};
    bool live = false;
    bool static_rgb31 = false;
    int tube_target = -1;
    ClockDisplay face{};
    Reading meter{};
    bool level_known() const {
      return power.known && power.awake && !power.blanked && !power.throttled &&
             meter.valid && meter.on_time != 0;
    }
    Lamps lamps{};
    AntiPoisoning::State anti{};
    NightMode::State night{};
    LedColours::State colours{};
    OnOffTimer::State weekly{};
    char action[100] = "Waiting for the clock";
    char timer[56] = "No timer reply";
    char measure[70] = "Waiting for the clock";
    time_t sampled_at = 0;
    time_t verified_at = 0;
    char hardware[8] = "-";
    char firmware[12] = "-";
    char network[80] = "Waiting for Wi-Fi";
    char result[100] = "Waiting for the NIX6";
  };
  NixUSB bus{};
  State status{};
  QueueHandle_t mailbox = nullptr;
  std::atomic<bool> online{false};
  std::atomic<bool> requested{false};
  const char *host = nullptr;
  int64_t next_scan_ms = 0;

  QueueHandle_t actions = nullptr;
  Request last_rgb{};
  uint32_t last_colour_write = 0, last_weekly_write = 0;
  int64_t tube_deadline = 0;
  int64_t sample_due = 0, lamps_due = 0, live_until = 0, ha_due = 0, light_check = 0;
  unsigned next_session = 0;
  struct Viewer {
    uint32_t token = 0;
    uint8_t mode = 0;
    int64_t expires = 0;
  };
  Viewer viewers[6]{};
  // The tab renews every five seconds. A lost close request expires on the S3.
  void set_view(const Request &q) {
    Viewer *slot = nullptr;
    for (auto &v : viewers) {
      if (v.token == q.viewer) { slot = &v; break; }
      if (v.expires <= q.at) slot = &v;
    }
    if (slot) *slot = q.view_mode ? Viewer{q.viewer, q.view_mode, q.at + 15000} : Viewer{};
  }
  unsigned period(int64_t now) const {
    unsigned ms = now < live_until ? 1000 : 15000;
    for (const auto &v : viewers) {
      if (v.expires <= now) continue;
      if (v.mode == 2) return 100;
      ms = 500;
    }
    return ms;
  }
  unsigned wait_ms() const {
    if (!bus.dev || bus.gone) return 50;
    return unsigned(std::clamp<int64_t>(sample_due - NixUSB::ms(), 1, 50));
  }
  // Browser heartbeats enable read-only RTC observation. No browser, no extra
  // USB traffic. Never substitute the browser's time or a projected NTP value.
  std::atomic<bool> watch_clock{false};
  int64_t watch_until = 0, face_due = 0, power_due = 0;
  void service_face() {
    if (!bus.dev || bus.gone) return;
    int64_t now = NixUSB::ms();
    if (watch_clock.exchange(false)) {
      if (now >= watch_until) face_due = power_due = 0;
      watch_until = now + 25000;
    }
    if (now >= watch_until) {
      if (status.face.known) {
        status.face.observe(nullptr);
        publish();
      }
      return;
    }
    if (now < face_due) return;
    // Reuse recent power observations from the measurement poll.
    if (now >= power_due) power_read();
    uint8_t frame[NIX_FRAME];
    const bool ok = !bus.gone && bus.read_command(NIX_READ,frame);
    status.face.observe(ok ? frame : nullptr);
    // Watch for second edges without making a USB round trip for every digit.
    face_due = NixUSB::ms() + (ok ? 200 : 1000);
    publish();
  }
  bool submit(Request q) {
    if (!actions) return false;
    q.at = NixUSB::ms();
    return xQueueSend(actions, &q, 0) == pdTRUE;
  }
  void new_connection(bool up) {
    last_rgb = Request{};
    status.details = DeviceDetails{};
    status.face = ClockDisplay{};
    status.night = NightMode::State{};
    status.colours = LedColours::State{};
    status.weekly = OnOffTimer::State{};
    last_colour_write = last_weekly_write = 0;
    watch_until = face_due = power_due = 0;
    status.meter = Reading{};
    status.lamps = Lamps{};
    // Keep a possible Stop available on reconnect. No settings or commands
    // from the previous device may be replayed.
    const bool pending = status.anti.stop_pending;
    status.anti = AntiPoisoning::State{};
    status.anti.stop_pending = pending;
    status.power = up ? bus.power : DisplayStatus{};
    status.static_rgb31 = up && bus.firmware_code == 9;
    status.tube_target = -1;
    tube_deadline = 0;
    if (++next_session == 0) ++next_session;
    status.session = next_session;
    status.live = false;
    live_until = ha_due = light_check = lamps_due = 0;
    for (auto &v : viewers) v = Viewer{};
    status.period_ms = 15000;
    sample_due = NixUSB::ms()+650;
    note(status.measure, sizeof(status.measure), up ? "Waiting for first reading" : "Clock disconnected");
    note(status.action, sizeof(status.action), up ? "Ready" : "Clock disconnected");
    note(status.timer, sizeof(status.timer), "No timer reply");
    if (actions) xQueueReset(actions);
  }
  // One attempt per gesture. A lost reply must not restart a timer or replay a beep.
  void report_action(const Request &q, bool ok, const char *detail = nullptr) {
    ++status.receipt;
    if (detail) snprintf(status.action,sizeof(status.action),"%s · %s",title(q.op),detail);
    else if (ok) snprintf(status.action,sizeof(status.action),"%s · acknowledged",title(q.op));
    else if (bus.rejected)
      snprintf(status.action,sizeof(status.action),"%s · %s (0x%02X)",title(q.op),
               rejection(bus.rejected),unsigned(bus.rejected));
    else snprintf(status.action,sizeof(status.action),"%s · no valid reply",title(q.op));
    publish();
  }
  void timer_snapshot(const uint8_t *reply) {
    unsigned left = be32(reply + 1);
    if (left > 359999) {
      note(status.timer,sizeof(status.timer),"No remaining time in reply");
      return;
    }
    snprintf(status.timer,sizeof(status.timer),"%02u:%02u:%02u · %s",left/3600,(left/60)%60,left%60,
             !left ? "stopped" : (reply[5]&4) ? "paused" : "running");
  }
  bool get_lamps() {
    uint8_t p[64];
    if (!bus.read_command(9,p) || !lighting(p,status.lamps)) return false;
    // Dimming the tubes must not undo a physical LED switch-off.
    if (status.lamps.led_options & 0x80) last_rgb = Request{};
    return true;
  }
  void power_read(DeviceDetails *details = nullptr) {
    power_due = NixUSB::ms() + 1000;
    uint8_t p[64];
    status.power = DisplayStatus{};
    const bool valid = bus.read_command(NIX_INFO,p) && nix_application(p);
    if (valid) status.power.observe(p);
    // A clock-face refresh can fall between polls. Keep diagnostics paired
    // with the measurement taken in the same poll.
    if (details) {
      if (valid) details->observe(p);
      else *details = DeviceDetails{};
    }
  }
  bool sample_clock(bool refresh = false) {
    const int64_t started = NixUSB::ms();
    const unsigned interval = period(started);
    // Keep the start-to-start spacing independent of USB transfer time. Rebase
    // after an overrun (e.g. an RTC sync) instead of replaying missed polls.
    const bool on_time = !refresh && interval == status.period_ms && started >= sample_due &&
                         started - sample_due <= 10;
    sample_due = (on_time ? sample_due : started) + interval;
    status.period_ms = interval;
    status.live = started < live_until;
    const bool check_lights = light_check && started >= light_check;
    const bool was_valid = status.meter.valid;
    power_read(&status.details);
    uint8_t data[64];
    const bool good = !bus.gone && bus.read_command(0x11,data) && measurements(data,status.meter);
    if (!good) status.meter = Reading{};
    if (!bus.gone && (refresh || check_lights || started >= lamps_due)) {
      if (!get_lamps()) status.lamps = Lamps{};
      lamps_due = started + 30000;
    }
    // Web polling is independent of the normal Home Assistant update rate.
    if (refresh || started + 10 >= ha_due || was_valid != good) {
      ++status.ha_rev;
      ha_due = started + 15000;
    }
    if (check_lights) {
      ++status.light_rev;
      light_check = 0;
    }
    ++status.sample_rev;
    const int64_t now = NixUSB::ms();
    if (sample_due <= now) sample_due = now + interval;
    if (interval == 15000) sample_due = std::min(sample_due, ha_due);
    if (light_check) sample_due = std::min(sample_due, light_check);
    // The clock fades through intermediate steps. Report those on the meter
    // without moving the requested slider. Bound the wait if a command failed
    // or the level was changed again at the clock.
    if (status.tube_target >= 0) {
      if ((status.level_known() && status.meter.level == status.tube_target) ||
          now >= tube_deadline) {
        status.tube_target = -1;
      } else {
        sample_due = std::min(sample_due, now + 150);
      }
    }
    note(status.measure,sizeof(status.measure),
      !good ? "No valid 0x11 measurement" :
      !status.power.known ? "Display power unavailable" :
      interval == 100 ? "High Speed · 100 ms" :
      interval == 500 ? "Live · 500 ms" :
      status.live ? "Live · every second" :
      !status.lamps.known ? "Sensors OK · no 0x09 lighting reply" :
      "Normal · every 15 seconds");
    publish();
    return good;
  }
  void recheck_lighting() {
    light_check = NixUSB::ms() + 350;
    if (status.period_ms > 350) sample_due = std::min(sample_due, light_check);
  }
  void operate(const Request &q) {
    if (q.session != status.session || !status.connected || bus.gone) return;
    if (q.op == FORMAT) {
      auto &face = status.face;
      if (NixUSB::ms() - q.at > 5000) {
        face.reply = q.format.id;
        face.result(false, "Request expired. No change sent.");
      } else {
        face.change(bus, q.format, status.session, blocked);
      }
      if (blocked) clock_note("Option bytes changed. Writes paused until S3 restart");
      report_action(q,face.success,face.detail);
      return;
    }
    if (q.op == NIGHT || q.op == COLOURS || q.op == WEEKLY) {
      uint8_t color[3]{};
      if (last_rgb.on) {
        color[0]=last_rgb.g; color[1]=last_rgb.r; color[2]=last_rgb.b;
      }
      const uint8_t *manual = last_rgb.op==RGB ? color : nullptr;
      const bool expired = NixUSB::ms() - q.at > 5000;
      auto complete = [&](auto &state, const auto &cmd) {
        if (expired) {
          state = {};
          state.id = cmd.id;
          state.result(false,"Request expired. No changes sent.");
        }
        if (blocked) clock_note("Option bytes changed. Writes paused until S3 restart");
        if (cmd.action == 'A') {
          if (q.op != WEEKLY) {
            recheck_lighting();
            lamps_due = 0;
          }
          report_action(q,state.ok,state.message);
        } else publish();
      };
      if (q.op == WEEKLY) {
        if (!expired) status.weekly.execute(bus,q.weekly,status.session,blocked,last_weekly_write);
        complete(status.weekly,q.weekly);
      } else if (q.op == COLOURS) {
        if (!expired) status.colours.execute(bus,q.colours,status.session,blocked,last_colour_write,manual);
        complete(status.colours,q.colours);
      } else {
        if (!expired) status.night.execute(bus,q.night,status.session,blocked,manual);
        complete(status.night,q.night);
      }
      return;
    }
    if (q.op == ANTI) {
      auto &ap = status.anti;
      if (NixUSB::ms() - q.at > 5000) {
        ap.id = q.anti.id;
        ap.result(false, "Request expired. No command sent.");
      } else {
        ap.execute(bus, q.anti, status.session, blocked);
      }
      if (q.anti.action == 'R') publish();
      else report_action(q, ap.ok, ap.message);
      return;
    }
    if (NixUSB::ms() - q.at > 5000) {
      if (q.op != VIEW) report_action(q,false,"request expired");
      return;
    }
    if (q.op == VIEW) {
      set_view(q);
      return;
    }
    if (q.op == SAMPLE || q.op == LIVE) {
      if (q.op == LIVE) live_until = NixUSB::ms()+60000;
      bool ok = sample_clock(true);
      report_action(q,ok,ok ? "readings updated" : "measurements unavailable");
      return;
    }
    if (blocked) { report_action(q,false,"writes paused"); return; }
    uint8_t tx[64]{}, rx[64]{};
    bool ok = false;
    bus.rejected = 0;
    if (q.op == RGB || q.op == TUBES || q.op == AUTO) {
      // Turning the tubes off or waking them does not require a colour write.
      bool need_level = q.op == TUBES && q.on &&
                        (status.tube_target >= 0 || !status.meter.valid || status.power.throttled ||
                         !status.meter.on_time || q.level != status.meter.level);
      if (q.op == TUBES || q.op == AUTO) status.tube_target = -1;
      if (q.op == TUBES && (!q.on || !status.power.known || !status.power.awake)) {
        ok = feature(q,tx) && bus.exchange(tx,rx);
        if (ok) { status.power.known = false; power_due = 0; }
        if (!ok || !need_level) {
          report_action(q,ok);
          recheck_lighting();
          return;
        }
        vTaskDelay(pdMS_TO_TICKS(180));
        bus.service(0);
        if (bus.gone) return;
      }
      if (q.op == TUBES && !need_level) {
        report_action(q,true,"already at this level");
        return;
      }
      if (q.op == TUBES && !get_lamps()) {
        report_action(q,false,"lighting settings unavailable");
        recheck_lighting();
        return;
      }
      if (!lights(q,status.lamps,last_rgb,tx)) {
        report_action(q,false,"invalid lighting request");
        return;
      }
      ok = bus.exchange(tx,rx);
      if (ok && save_error(rx)) {
        report_action(q,false,"clock reported a settings error");
        recheck_lighting();
        return;
      }
      if (ok && q.op == TUBES) {
        status.tube_target = q.level;
        tube_deadline = NixUSB::ms() + 2000;
      } else if (ok && q.op == RGB) {
        last_rgb = q;
      } else if (ok && q.op == AUTO) {
        last_rgb = Request{};
      }
      recheck_lighting();
    } else {
      if (!feature(q,tx)) { report_action(q,false,"invalid request"); return; }
      ok = bus.exchange(tx,rx);
      if (ok && (q.op==START || q.op==PAUSE || q.op==RESUME || q.op==STOP))
        timer_snapshot(rx);
    }
    report_action(q,ok);
  }
  void service_controls() {
    if (!bus.dev || bus.gone) return;
    Request q;
    if (actions && xQueueReceive(actions,&q,0) == pdTRUE) {
      operate(q);
      if (bus.gone) return;
    }
    const int64_t now = NixUSB::ms();
    if (now >= sample_due || period(now) != status.period_ms) sample_clock();
  }

  // Only the worker touches bus, Plan and status. The loop consumes copies.
  void publish() { xQueueOverwrite(mailbox, &status); }
  static void note(char *dest, size_t capacity, const char *value) {
    snprintf(dest, capacity, "%s", value);
  }
  void network_note(const char *value) { note(status.network, sizeof(status.network), value); }
  void clock_note(const char *value) { note(status.result, sizeof(status.result), value); }
  void set_connected(bool connected) {
    status.connected = connected;
    new_connection(connected);
    note(status.hardware, sizeof(status.hardware), connected ? bus.hardware : "-");
    note(status.firmware, sizeof(status.firmware), connected ? bus.firmware : "-");
    if (blocked) clock_note("Option bytes changed. Writes paused until S3 restart");
    else if (!connected) clock_note("Waiting for the NIX6 over USB");
    else if (!clock_zone.load()) clock_note("Open the dashboard to detect the time zone");
    else if (!trusted()) clock_note("NIX6 connected. Waiting for network time");
    else clock_note("NIX6 connected. Sync pending");
    publish();
  }

  // A connected UDP socket accepts a reply from the selected peer only.
  bool sample_network() {
    struct addrinfo hints{};
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;
    struct addrinfo *peers = nullptr;
    if (getaddrinfo(host, "123", &hints, &peers) != 0) return false;
    bool ok = false;
    for (auto *p = peers; p && !ok && online.load(); p = p->ai_next) {
      int fd = ::socket(p->ai_family, SOCK_DGRAM, IPPROTO_UDP);
      if (fd < 0) continue;
      struct timeval limit{};
      limit.tv_sec = 3;
      if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &limit, sizeof(limit)) == 0 &&
          connect(fd, p->ai_addr, p->ai_addrlen) == 0) {
        uint8_t query[48], reply[128];
        ntp_request(query, NixUSB::wall_us(), esp_random());
        int64_t start = esp_timer_get_time();
        if (send(fd, query, sizeof(query), 0) == sizeof(query)) {
          int n = recv(fd, reply, sizeof(reply), 0);
          int64_t rtt = esp_timer_get_time() - start;
          int64_t utc = 0;
          if (n >= 48 && ntp_sample(query, reply, size_t(n), rtt, &utc)) {
            struct timeval tv{};
            tv.tv_sec = utc / 1000000;
            tv.tv_usec = utc % 1000000;
            if (settimeofday(&tv, nullptr) == 0 && sampled(tv.tv_sec)) {
              status.sampled_at = tv.tv_sec;
              ok = true;
            }
          }
        }
      }
      close(fd);
    }
    if (peers) freeaddrinfo(peers);
    return ok;
  }

  void step() {
    if (requested.exchange(false)) force();
    if (bus.gone) {
      bus.detach();
      next_scan_ms = 0;
      set_connected(false);
    }
    if (!bus.dev && NixUSB::ms() >= next_scan_ms) {
      next_scan_ms = NixUSB::ms() + 3000;
      if (bus.discover()) {
        attached(time(nullptr));
        set_connected(true);
      }
    }
    // A new installation can read the clock, but must never set its RTC
    // to a guessed zone (including UTC) while waiting for the dashboard.
    if (!clock_zone.load()) {
      if (strcmp(status.network, "Waiting for the first dashboard visit") != 0) {
        network_note("Waiting for the first dashboard visit");
        publish();
      }
      service_controls();
      service_face();
      return;
    }
    poll_cron(NixUSB::wall_us());
    if (ntp_due) {
      if (!online.load()) {
        if (strcmp(status.network, "Waiting for Wi-Fi") != 0) {
          network_note("Waiting for Wi-Fi");
          publish();
        }
      } else if (NixUSB::ms() >= next_query_ms) {
        network_note("Requesting network time");
        publish();
        if (sample_network()) {
          network_note("Time received");
          if (bus.dev && !blocked) clock_note("Time received. Sync pending");
        } else {
          snprintf(status.network, sizeof(status.network), "No usable reply. Retrying in %d s", retry_s);
          failed_query(NixUSB::ms());
        }
        publish();
        // A disconnect may have arrived during DNS or UDP operations.
        bus.service(0);
        if (bus.gone) return;
      }
    }
    // The RTC always gets first use of the bus when a sync is due.
    if (!bus.dev) return;
    if (!wants_write(time(nullptr))) {
      service_controls();
      service_face();
      return;
    }
    const time_t verified = bus.sync(*this);
    if (verified) {
      status.verified_at = verified;
      face_due = 0;
      if (sync_save) {
        snprintf(status.result, sizeof(status.result),
                 "RTC verified. Options unchanged. Check settings flags 0x%02X, flash status 0x%02X",
                 unsigned(sync_options), unsigned(sync_save));
      } else if (sync_options) {
        snprintf(status.result, sizeof(status.result),
                 "RTC verified. All seven options unchanged. Settings flags 0x%02X. No erase reported (0x00)",
                 unsigned(sync_options));
      } else clock_note("Verified by NIX6. All seven option bytes match");
      publish();
    } else if (blocked) {
      clock_note("Option bytes changed. Writes paused until S3 restart");
      publish();
    } else {
      bus.detach();
      next_scan_ms = NixUSB::ms() + 30000;
      set_connected(false);
      if (bus.rejected) snprintf(status.result, sizeof(status.result),
                                 "Sync unverified. %s Retrying USB in 30 s", rejection(bus.rejected));
      else clock_note("Sync unverified. Retrying USB in 30 s");
      publish();
    }
  }
  static void task(void *ctx) {
    auto *self = static_cast<Bridge *>(ctx);
    if (!self->bus.begin()) {
      self->clock_note("USB client failed to start. Restart the S3");
      self->publish();
      vTaskDelete(nullptr);
      return;
    }
    self->publish();
    for (;;) {
      self->bus.service(self->wait_ms());
      self->step();
    }
  }
  bool start(const char *name) {
    // An old tab must not be able to reuse the first USB session after reboot.
    next_session = esp_random();
    host = name;
    mailbox = xQueueCreate(1, sizeof(State));
    if (!mailbox) return false;
    actions = xQueueCreate(12, sizeof(Request));
    if (!actions) {
      vQueueDelete(mailbox);
      mailbox = nullptr;
      return false;
    }
    if (xTaskCreate(task, "nix6-usb", 8192, this, 4, nullptr) != pdPASS) {
      vQueueDelete(actions);
      actions = nullptr;
      vQueueDelete(mailbox);
      mailbox = nullptr;
      return false;
    }
    return true;
  }
};

}  // namespace nixiesync
