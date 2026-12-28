// Listening to Wi-Fi waves (CSI): how much the router's signal changes when something moves. The motors are not
// involved.
//  /waves?on=1     turns it on (the router must send packets to the robot: a fast ping from the PC is enough)
//  /waves?from=N   binary, one WaveSample (below) for each sample from number N on; v holds 64 pairs (imaginary, real)
//  /waves?off=1    turns it off and restores the Wi-Fi power saving
#pragma once
#include <esp_wifi.h>

struct __attribute__((packed)) WaveSample {
  uint32_t n, ms;
  int8_t dbm;
  uint8_t channel, invalid, zero;
  int8_t v[128];
};

static WaveSample *waves = nullptr;
static uint32_t wavesMax = 0;
static volatile uint32_t wavesCount = 0;
static bool wavesOn = false;
static uint8_t wavesAp[6];
static wifi_ps_type_t wavesSleep;  // Wi-Fi power saving to restore at the end
static portMUX_TYPE wavesMux = portMUX_INITIALIZER_UNLOCKED;

static void IRAM_ATTR onWave(void *, wifi_csi_info_t *i) {
  if (!i || !i->buf || i->len < 128) return;
  portENTER_CRITICAL(&wavesMux);
  if (!waves || memcmp(i->mac, wavesAp, 6)) {
    portEXIT_CRITICAL(&wavesMux);
    return;
  }
  WaveSample &o = waves[wavesCount % wavesMax];
  o.n = wavesCount;
  o.ms = millis();
  o.dbm = i->rx_ctrl.rssi;
  o.channel = i->rx_ctrl.channel;
  o.invalid = i->first_word_invalid;
  o.zero = 0;
  memcpy(o.v, i->buf, 128);
  wavesCount = wavesCount + 1;
  portEXIT_CRITICAL(&wavesMux);
}

void wavesStop() {
  if (!waves) return;
  esp_wifi_set_csi(false);
  esp_wifi_set_csi_rx_cb(nullptr, nullptr);
  portENTER_CRITICAL(&wavesMux);
  WaveSample *old = waves;
  waves = nullptr;  // a packet still on its way does not find it any more
  wavesCount = 0;
  portEXIT_CRITICAL(&wavesMux);
  free(old);
  WiFi.setSleep(wavesSleep);
  wavesOn = false;
}

String wavesStart() {
  if (wavesOn) return String("on, slots ") + wavesMax;
  uint8_t *ap = WiFi.BSSID();  // nullptr if the link has just gone
  if (WiFi.status() != WL_CONNECTED || !ap) return "not connected to the home Wi-Fi";
  memcpy(wavesAp, ap, 6);
  wavesMax = psramFound() ? 3000 : 250;
  waves =
      (WaveSample *)(psramFound() ? ps_malloc(wavesMax * sizeof(WaveSample)) : malloc(wavesMax * sizeof(WaveSample)));
  if (!waves) return "out of memory";
  wavesSleep = WiFi.getSleep();
  WiFi.setSleep(false);
  wifi_csi_config_t c = {};
  c.lltf_en = true;
  c.htltf_en = false;
  c.stbc_htltf2_en = false;
  c.ltf_merge_en = false;
  c.channel_filter_en = false;
  c.manu_scale = false;
  esp_err_t e = esp_wifi_set_csi_config(&c);
  if (!e) e = esp_wifi_set_csi_rx_cb(&onWave, nullptr);
  if (!e) e = esp_wifi_set_csi(true);
  if (e) {
    wavesStop();
    return String("error ") + esp_err_to_name(e);
  }
  wavesOn = true;
  return String("on, slots ") + wavesMax;
}

template <class S>
void wavesRoute(S &server) {
  if (server.hasArg("on")) {
    server.send(200, "text/plain", wavesStart());
    return;
  }
  if (server.hasArg("off")) {
    wavesStop();
    server.send(200, "text/plain", "off");
    return;
  }
  if (!server.hasArg("from")) {
    server.send(200, "application/json",
                String("{\"on\":") + (wavesOn ? "true" : "false") + ",\"samples\":" + wavesCount +
                    ",\"dbm\":" + WiFi.RSSI() + ",\"channel\":" + WiFi.channel() + "}");
    return;
  }
  if (!waves) {
    server.send(409, "text/plain", "off");
    return;
  }
  uint32_t from = strtoul(server.arg("from").c_str(), nullptr, 10), end = wavesCount;
  if (end > wavesMax - 100 && from < end - (wavesMax - 100)) from = end - (wavesMax - 100);
  if (from > end) from = end;
  if (end - from > 400) end = from + 400;
  server.setContentLength((end - from) * sizeof(WaveSample));
  server.send(200, "application/octet-stream", "");
  static WaveSample b[10];
  for (uint32_t k = from; k < end;) {
    int q = 0;
    while (q < 10 && k < end) {
      portENTER_CRITICAL(&wavesMux);
      b[q++] = waves[k++ % wavesMax];
      portEXIT_CRITICAL(&wavesMux);
      if (b[q - 1].n != k - 1) {  // too slow, newer samples have taken its place: a short answer is an error for the PC
        server.client().stop();
        return;
      }
    }
    server.sendContent((const char *)b, q * sizeof(WaveSample));
  }
}
