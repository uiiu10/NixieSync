#pragma once

#include "schedule.h"
#include <sys/time.h>
#include <esp_system.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <usb/usb_host.h>

namespace nixiesync {

// USBHost in ESPHome owns installation and services daemon events.
// This task is its sole device client. Only one transfer is outstanding.
struct NixUSB : Protocol {
  usb_host_client_handle_t client = nullptr;
  usb_device_handle_t dev = nullptr;
  usb_transfer_t *tr = nullptr;
  bool gone = false;
  DisplayStatus power{};
  uint8_t firmware_code = 0;
  uint8_t rejected = 0;
  bool completed = false;
  char hardware[8] = "-";
  char firmware[12] = "-";

  static int64_t ms() { return esp_timer_get_time() / 1000; }
  static void event(const usb_host_client_event_msg_t *e, void *ctx) {
    auto *self = static_cast<NixUSB *>(ctx);
    if (e->event == USB_HOST_CLIENT_EVENT_DEV_GONE && e->dev_gone.dev_hdl == self->dev)
      self->gone = true;
  }
  static void completion(usb_transfer_t *t) {
    static_cast<NixUSB *>(t->context)->completed = true;
  }
  bool begin() {
    usb_host_client_config_t cfg{};
    cfg.is_synchronous = false;
    cfg.max_num_event_msg = 8;
    cfg.async.client_event_callback = event;
    cfg.async.callback_arg = this;
    if (usb_host_client_register(&cfg, &client) != ESP_OK) return false;
    if (usb_host_transfer_alloc(NIX_FRAME, 0, &tr) != ESP_OK) {
      usb_host_client_deregister(client);
      client = nullptr;
      return false;
    }
    return true;
  }
  void service(unsigned wait_ms) {
    usb_host_client_handle_events(client, pdMS_TO_TICKS(wait_ms));
  }
  bool packet(uint8_t ep, uint8_t *data) {
    if (!dev || gone) return false;
    completed = false;
    tr->device_handle = dev;
    tr->bEndpointAddress = ep;
    tr->callback = completion;
    tr->context = this;
    tr->num_bytes = NIX_FRAME;
    if (ep == 0x01) memcpy(tr->data_buffer, data, NIX_FRAME);
    if (usb_host_transfer_submit(tr) != ESP_OK) return false;
    const int64_t end = ms() + 1500;
    while (!completed && ms() < end) service(10);
    if (!completed) {
      // IDF still owns this buffer until cancellation completes.
      usb_host_endpoint_halt(dev, ep);
      usb_host_endpoint_flush(dev, ep);
      const int64_t deadline = ms() + 1500;
      while (!completed && ms() < deadline) service(10);
      if (!completed) esp_restart();
      if (!gone) usb_host_endpoint_clear(dev, ep);
      return false;
    }
    if (gone || tr->status != USB_TRANSFER_STATUS_COMPLETED || tr->actual_num_bytes != NIX_FRAME)
      return false;
    if (ep == 0x81) memcpy(data, tr->data_buffer, NIX_FRAME);
    return true;
  }
  bool exchange(uint8_t *tx, uint8_t *rx) {
    rejected = 0;
    if (!packet(0x01, tx)) return false;
    vTaskDelay(pdMS_TO_TICKS(2));
    if (!packet(0x81,rx) || !nix_valid_packet(rx)) return false;
    if (rx[0] == 0xff && rx[1] == tx[0]) rejected = rx[2] ? rx[2] : 0xff;
    return reply_matches(tx, rx);
  }
  bool read_command(uint8_t op, uint8_t *out) {
    uint8_t tx[NIX_FRAME];
    nix_read_packet(tx, op);
    if (exchange(tx, out)) return true;
    // One bounded retry for a transient negative reply to a read. Never
    // retry a command that could change the clock or clear a pending timer.
    if (gone || (rejected != 1 && rejected != 4)) return false;
    vTaskDelay(pdMS_TO_TICKS(2));
    return exchange(tx, out);
  }
  static bool endpoints(const usb_config_desc_t *cfg) {
    if (!cfg || cfg->bConfigurationValue != 1) return false;
    auto p = reinterpret_cast<const uint8_t *>(cfg);
    const uint8_t *end = p + cfg->wTotalLength;
    bool match = false, in_ep = false, out_ep = false;
    while (end - p >= 2 && p[0] >= 2 && p[0] <= end - p) {
      if (p[1] == 4 && p[0] >= 9) match = (p[2] == 0 && p[3] == 0);
      if (match && p[1] == 5 && p[0] >= 7) {
        unsigned mps = p[4] | ((p[5] & 7u) << 8);
        unsigned type = p[3] & 3u;
        if ((type == USB_TRANSFER_TYPE_BULK || type == USB_TRANSFER_TYPE_INTR) &&
            mps != 0 && NIX_FRAME % mps == 0) {
          if (p[2] == 0x81) in_ep = true;
          if (p[2] == 0x01) out_ep = true;
        }
      }
      p += p[0];
    }
    return in_ep && out_ep;
  }
  void detach() {
    if (dev) {
      usb_host_interface_release(client, dev, 0);
      if (usb_host_device_close(client, dev) != ESP_OK) esp_restart();
    }
    dev = nullptr;
    gone = false;
  }
  bool discover() {
    uint8_t list[8];
    int count = 0;
    if (usb_host_device_addr_list_fill(sizeof(list), list, &count) != ESP_OK) return false;
    for (int i = 0; i < count; i++) {
      usb_device_handle_t d;
      const usb_device_desc_t *desc;
      const usb_config_desc_t *cfg;
      if (usb_host_device_open(client, list[i], &d) != ESP_OK) continue;
      if (usb_host_get_device_descriptor(d, &desc) != ESP_OK ||
          desc->idVendor != 0x04d8 || desc->idProduct != 0xeead ||
          usb_host_get_active_config_descriptor(d, &cfg) != ESP_OK || !endpoints(cfg) ||
          usb_host_interface_claim(client, d, 0, 0) != ESP_OK) {
        usb_host_device_close(client, d);
        continue;
      }
      dev = d;
      gone = false;
      uint8_t info[NIX_FRAME];
      if (read_command(NIX_INFO, info) && nix_application(info)) {
        power.observe(info);
        firmware_code = info[7];
        snprintf(hardware, sizeof(hardware), "%c%d", 'A' + (info[6] >> 4), info[6] & 15);
        snprintf(firmware, sizeof(firmware), "v%d.%d", 1 + (info[7] >> 6), info[7] & 63);
        return true;
      }
      detach();
    }
    return false;
  }
  static int64_t wall_us() {
    struct timeval t{};
    gettimeofday(&t, nullptr);
    return int64_t(t.tv_sec) * 1000000 + t.tv_usec;
  }
  time_t sync(Plan &plan) {
    uint8_t before[NIX_FRAME], tx[NIX_FRAME], ack[NIX_FRAME], after[NIX_FRAME];
    if (!dev || gone || !plan.wants_write(time(nullptr)) || !read_command(NIX_READ, before))
      return 0;
    int64_t now = wall_us();
    int64_t target = plan.edge_us(now);
    // Never block the ESPHome loop or precompute the seconds byte before waiting.
    while (now < target) {
      int delay_ms = (target - now + 999) / 1000;
      if (delay_ms > 2100) return 0;
      vTaskDelay(pdMS_TO_TICKS(delay_ms) + (pdMS_TO_TICKS(delay_ms) == 0));
      now = wall_us();
    }
    if (!nix_time_packet(tx, before, now / 1000000)) return 0;
    const int64_t started = esp_timer_get_time();
    if (!exchange(tx, ack) || !(ack[2] & 1) || !read_command(NIX_READ, after)) return 0;
    return plan.confirm(before, ack, after, now, esp_timer_get_time() - started);
  }
};

}  // namespace nixiesync
