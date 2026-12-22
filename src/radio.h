#pragma once
// Called on demand from loop(). No background scan survives a page change.
struct ScanReport {
  const char *step = "Station";
  esp_err_t error = ESP_OK;
  uint16_t count = 0;
  int rssi = -128;
  int channel = 0;
  bool modeFailed = false;
  bool ok() const { return !modeFailed && error == ESP_OK; }
};

static ScanReport scanOnce() {
  ScanReport result;
  WiFi.persistent(false);
  WiFi.setAutoReconnect(false);
  if (!WiFi.mode(WIFI_STA)) {
    result.modeFailed = true;
    return result;
  }
  delay(350);
  wifi_scan_config_t cfg = {};
  cfg.show_hidden = true;
  cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
  cfg.scan_time.active.min = 40;
  cfg.scan_time.active.max = 150;
  result.step = "Scan";
  result.error = esp_wifi_scan_start(&cfg, true);
  if (result.error != ESP_OK) return result;
  result.step = "AP count";
  result.error = esp_wifi_scan_get_ap_num(&result.count);
  if (result.error != ESP_OK) return result;
  if (result.count == 0) return result;
  // IDF returns records in descending signal order and releases its list.
  // Read only one. Never display or log SSIDs or BSSIDs.
  wifi_ap_record_t strongest = {};
  uint16_t take = 1;
  result.step = "Read AP";
  result.error = esp_wifi_scan_get_ap_records(&take, &strongest);
  if (result.error == ESP_OK && take && result.count) {
    result.rssi = strongest.rssi;
    result.channel = strongest.primary;
  }
  return result;
}
