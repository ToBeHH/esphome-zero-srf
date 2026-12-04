#include "zero_ble.h"

#ifdef USE_ESP32

#include <cinttypes>
#include <cstdarg>
#include <cstdio>
#include <cmath>
#include <cstring>
#include <strings.h>

#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

namespace esphome::zero_ble {

static const char *const TAG = "zero_ble";

// ---------------------------------------------------------------------------------------------
// Protocol constants
// ---------------------------------------------------------------------------------------------
static constexpr uint16_t TIO_SERVICE_UUID16 = 0xFEFB;  // Telit (Stollmann) Terminal I/O
static const char *const UUID_DATA_TX = "00000001-0000-1000-8000-008025000000";     // write w/o rsp
static const char *const UUID_DATA_RX = "00000002-0000-1000-8000-008025000000";     // notify
static const char *const UUID_CREDITS_RX = "00000003-0000-1000-8000-008025000000";  // write
static const char *const UUID_CREDITS_TX = "00000004-0000-1000-8000-008025000000";  // indicate
static const char *const UUID_MTU_RX = "00000009-0000-1000-8000-008025000000";      // write
static const char *const UUID_MTU_TX = "0000000A-0000-1000-8000-008025000000";      // indicate

static constexpr uint32_t RSSI_INTERVAL_MS = 30000;
static constexpr uint32_t SUMMARY_INTERVAL_MS = 30000;
static constexpr uint32_t PASSKEY_PREENTRY_VALID_MS = 180000;
static constexpr uint32_t SECURITY_FAIL_HOLDOFF_MS = 60000;
static constexpr uint8_t MAX_RESENDS = 2;
static constexpr size_t LOG_CHUNK = 32;
static constexpr size_t TEXT_HEX_MAX_BYTES = 75;  // keeps HA state < 255 chars

// Read requests that are documented as read-only (ZeroBLE request-only packets / ZeroLogs read table).
// Write/config commands are deliberately not reachable from here.
static constexpr uint16_t ALLOWED_READS[] = {
    PKT_PROTOCOL_VERSION, PKT_STATUS,        PKT_POWER_PACK,      PKT_BATTERY_STATUS,  PKT_MAIN_BOARD,
    PKT_DASH_STATS,       PKT_CONTROL_UNITS, PKT_ERROR_CODES,     PKT_FACTORY_MODES,   PKT_DISPLAY_CONFIG,
    PKT_MODE_CONFIG,      PKT_LIVE_DATA,     PKT_RANGE_ESTIMATION, PKT_CHARGE_CONFIG,  PKT_FEATURE_CONFIG,
};

using proto::STATUS_MASK_FROM;
using proto::STATUS_MASK_TO;

// ---------------------------------------------------------------------------------------------
// small helpers
// ---------------------------------------------------------------------------------------------
static void addr_to_str(uint64_t addr, char *buf, size_t len) {
  snprintf(buf, len, "%02X:%02X:%02X:%02X:%02X:%02X", (unsigned) ((addr >> 40) & 0xFF),
           (unsigned) ((addr >> 32) & 0xFF), (unsigned) ((addr >> 24) & 0xFF), (unsigned) ((addr >> 16) & 0xFF),
           (unsigned) ((addr >> 8) & 0xFF), (unsigned) (addr & 0xFF));
}

PacketTrigger::PacketTrigger(ZeroBLE *parent) { parent->add_packet_trigger(this); }

// ---------------------------------------------------------------------------------------------
// static protocol functions
// ---------------------------------------------------------------------------------------------
bool ZeroBLE::is_allowed_read(uint16_t type) {
  for (auto t : ALLOWED_READS) {
    if (t == type)
      return true;
  }
  return false;
}

const char *ZeroBLE::packet_name_(uint16_t type) {
  switch (type) {
    case PKT_PROTOCOL_VERSION:
      return "ProtocolVersion";
    case PKT_RESEND:
      return "Resend";
    case PKT_STATUS:
      return "Status";
    case PKT_POWER_PACK:
      return "PowerPack";
    case PKT_BATTERY_STATUS:
      return "BatteryStatus";
    case PKT_MAIN_BOARD:
      return "MainBoard";
    case PKT_DASH_STATS:
      return "DashStats";
    case PKT_CONTROL_UNITS:
      return "ControlUnits";
    case PKT_ERROR_CODES:
      return "ErrorCodes";
    case PKT_FACTORY_MODES:
      return "FactoryModes";
    case PKT_DISPLAY_CONFIG:
      return "DisplayConfig";
    case PKT_MODE_CONFIG:
      return "ModeConfig";
    case PKT_ACK:
      return "Ack";
    case PKT_LIVE_DATA:
      return "LiveData";
    case PKT_RANGE_ESTIMATION:
      return "RangeEstimation";
    case PKT_CHARGE_CONFIG:
      return "ChargeConfig";
    case PKT_FEATURE_CONFIG:
      return "FeatureConfig";
    default:
      return "Unknown";
  }
}

const char *ZeroBLE::smp_reason_str_(int reason) {
  switch (reason) {
    case ESP_AUTH_SMP_PASSKEY_FAIL:
      return "Passkey entry failed/wrong";
    case ESP_AUTH_SMP_OOB_FAIL:
      return "OOB not available";
    case ESP_AUTH_SMP_PAIR_AUTH_FAIL:
      return "Authentication requirements cannot be met (check security_level)";
    case ESP_AUTH_SMP_CONFIRM_VALUE_FAIL:
      return "Confirm value mismatch (wrong code?)";
    case ESP_AUTH_SMP_PAIR_NOT_SUPPORT:
      return "Pairing not supported (bike not in pairing mode?)";
    case ESP_AUTH_SMP_ENC_KEY_SIZE:
      return "Encryption key size too short";
    case ESP_AUTH_SMP_INVALID_CMD:
      return "Invalid SMP command";
    case ESP_AUTH_SMP_UNKNOWN_ERR:
      return "Unknown error";
    case ESP_AUTH_SMP_REPEATED_ATTEMPT:
      return "Too many attempts - wait a moment";
    case ESP_AUTH_SMP_INVALID_PARAMETERS:
      return "Invalid parameters";
    case ESP_AUTH_SMP_DHKEY_CHK_FAIL:
      return "DHKey check failed";
    case ESP_AUTH_SMP_NUM_COMP_FAIL:
      return "Numeric comparison rejected";
    case ESP_AUTH_SMP_INTERNAL_ERR:
      return "Internal error";
    case ESP_AUTH_SMP_UNKNOWN_IO:
      return "Unknown IO capability";
    case ESP_AUTH_SMP_INIT_FAIL:
      return "Failed to start pairing";
    case ESP_AUTH_SMP_CONFIRM_FAIL:
      return "Confirm failed";
    case ESP_AUTH_SMP_BUSY:
      return "Security request already in progress";
    case ESP_AUTH_SMP_ENC_FAIL:
      return "Encryption failed (bond deleted on bike? -> 'Delete bond' + pair again)";
    case ESP_AUTH_SMP_RSP_TIMEOUT:
      return "SMP timeout (code not entered in time?)";
    case ESP_AUTH_SMP_CONN_TOUT:
      return "Connection timeout during pairing";
    case 0x05:
      return "HCI: authentication failed";
    case 0x06:
      return "HCI: key missing (bond deleted on bike? -> 'Delete bond' + pair again)";
    default:
      return "see ESP-IDF esp_gap_ble_api.h";
  }
}

const char *ZeroBLE::get_link_state_str() const {
  switch (this->link_state_) {
    case LinkState::DISABLED:
      return "Disabled";
    case LinkState::NO_BIKE:
      return "No bike paired";
    case LinkState::SEARCHING:
      return "Searching for bike";
    case LinkState::CONNECTING:
      return "Connecting";
    case LinkState::DISCOVERING:
      return "GATT discovery";
    case LinkState::SECURING:
      return "Encrypting/pairing";
    case LinkState::WAIT_PASSKEY:
      return "Waiting for pairing code";
    case LinkState::SUBSCRIBING:
      return "Terminal I/O setup";
    case LinkState::READY:
      return "Connected";
    case LinkState::ERROR:
      return "Error";
  }
  return "?";
}

// ---------------------------------------------------------------------------------------------
// Component
// ---------------------------------------------------------------------------------------------
void ZeroBLE::setup() {
  this->parser_.set_callbacks(
      [this](uint16_t type, uint16_t counter, const uint8_t *payload, size_t len) {
        this->handle_packet_(type, counter, payload, len);
      },
      [this](proto::ParseIssue issue, const uint8_t *data, size_t len, uint32_t a, uint32_t b) {
        this->on_parse_issue_(issue, data, len, a, b);
      });
  this->address_pref_ = global_preferences->make_preference<uint64_t>(fnv1_hash("zero_ble_bike_addr_v1"));
  uint64_t stored = 0;
  if (this->fixed_address_ != 0) {
    this->set_bike_address_(this->fixed_address_, false);
    this->event_("Fixed bike address from YAML");
  } else if (this->address_pref_.load(&stored) && stored != 0) {
    this->set_bike_address_(stored, false);
    this->event_("Bike address loaded from flash");
  } else if (this->parent()->get_address() != 0) {
    this->set_bike_address_(this->parent()->get_address(), false);
    this->event_("Bike address taken from ble_client mac_address");
  } else {
    this->set_link_state_(LinkState::NO_BIKE);
    this->event_("No bike known yet - enable learn mode and put the bike into pairing mode");
  }
  PUBLISH_STATE(this->connected_binary_sensor_, false);
  PUBLISH_STATE(this->passkey_pending_binary_sensor_, false);
  this->values_pref_ = global_preferences->make_preference<PersistedValues>(fnv1_hash("zero_ble_values_v1"));
  this->persisted_.magic = PERSIST_MAGIC;
  this->persisted_.soc = NAN;
  this->persisted_.odometer_km = NAN;
  this->persisted_.charge_target = NAN;
  if (this->restore_values_)
    this->restore_values_from_flash_();
}

void ZeroBLE::restore_values_from_flash_() {
  PersistedValues v{};
  if (!this->values_pref_.load(&v) || v.magic != PERSIST_MAGIC) {
    ESP_LOGD(TAG, "No stored values in flash");
    return;
  }
  v.vin[sizeof(v.vin) - 1] = '\0';
  v.model[sizeof(v.model) - 1] = '\0';
  this->persisted_ = v;
  ESP_LOGI(TAG, "Last values from flash: SoC %.0f %%, odometer %.1f km, charge target %.0f %%, VIN %s", v.soc,
           v.odometer_km, v.charge_target, v.vin);
  if (!std::isnan(v.soc)) {
    this->update_soc_(v.soc);
  }
  if (!std::isnan(v.odometer_km))
    PUBLISH_STATE(this->odometer_sensor_, v.odometer_km);
  if (!std::isnan(v.charge_target))
    PUBLISH_STATE(this->charge_target_sensor_, v.charge_target);
  if (v.vin[0] != '\0') {
    this->last_vin_ = v.vin;
    PUBLISH_STATE(this->vin_text_sensor_, this->last_vin_);
  }
  if (v.model[0] != '\0') {
    this->last_model_ = v.model;
    PUBLISH_STATE(this->model_text_sensor_, this->last_model_);
  }
}

void ZeroBLE::mark_persist_() { this->persist_dirty_ = true; }

void ZeroBLE::persist_tick_() {
  // at most every 5 minutes; ESPHome additionally batches NVS writes (flash_write_interval)
  if (!this->restore_values_ || !this->persist_dirty_)
    return;
  const uint32_t now = millis();
  if (this->last_persist_ms_ != 0 && now - this->last_persist_ms_ < 300000)
    return;
  this->last_persist_ms_ = now;
  this->persist_dirty_ = false;
  this->values_pref_.save(&this->persisted_);
  ESP_LOGD(TAG, "Last values queued for writing to flash");
}

void ZeroBLE::dump_config() {
  char addr[20];
  addr_to_str(this->bike_address_, addr, sizeof(addr));
  ESP_LOGCONFIG(TAG,
                "Zero BLE (Gen3 / Terminal I/O):\n"
                "  Bike address       : %s\n"
                "  Poll interval      : %" PRIu32 " ms\n"
                "  Request timeout    : %" PRIu32 " ms\n"
                "  Initial credits    : %u\n"
                "  Chunk delay        : %" PRIu32 " ms\n"
                "  Security action    : %u (1=encrypt, 2=no_mitm, 3=mitm, 0=none)\n"
                "  Security timeout   : %" PRIu32 " ms\n"
                "  Name prefix        : %s\n"
                "  Mask sensitive     : %s\n"
                "  Idle release       : %" PRIu32 " ms (0=off)\n"
                "  GATT dump          : %s",
                this->bike_address_ ? addr : "(none)", this->poll_interval_ms_, this->request_timeout_ms_,
                this->initial_credits_, this->chunk_delay_ms_, this->security_action_, this->security_timeout_ms_,
                this->name_prefix_.c_str(), YESNO(this->mask_sensitive_), this->idle_release_ms_,
                YESNO(this->gatt_dump_));
}

void ZeroBLE::set_link_state_(LinkState s) {
  if (s == this->link_state_ && this->link_state_text_sensor_ != nullptr && this->link_state_text_sensor_->has_state())
    return;
  this->link_state_ = s;
  ESP_LOGI(TAG, "Status: %s", this->get_link_state_str());
  PUBLISH_STATE(this->link_state_text_sensor_, this->get_link_state_str());
  PUBLISH_STATE(this->connected_binary_sensor_, s == LinkState::READY);
  PUBLISH_STATE(this->passkey_pending_binary_sensor_, s == LinkState::WAIT_PASSKEY);
}

void ZeroBLE::event_(const char *fmt, ...) {
  char buf[200];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  ESP_LOGI(TAG, "Event: %s", buf);
  PUBLISH_STATE(this->last_event_text_sensor_, buf);
}

void ZeroBLE::set_bike_address_(uint64_t addr, bool persist) {
  this->bike_address_ = addr;
  char buf[20];
  addr_to_str(addr, buf, sizeof(buf));
  PUBLISH_STATE(this->bike_address_text_sensor_, addr ? buf : "-");
  if (persist) {
    this->address_pref_.save(&addr);
    global_preferences->sync();
  }
  if (addr != 0) {
    this->parent()->set_address(addr);
    this->parent()->set_auto_connect(true);
    if (this->enabled_ && this->link_state_ == LinkState::NO_BIKE)
      this->set_link_state_(LinkState::SEARCHING);
  } else {
    this->parent()->set_auto_connect(false);
    this->parent()->set_address(0);
    this->set_link_state_(LinkState::NO_BIKE);
  }
}

// ---------------------------------------------------------------------------------------------
// runtime controls
// ---------------------------------------------------------------------------------------------
void ZeroBLE::set_enabled(bool enabled) {
  this->enabled_ = enabled;
  this->holdoff_until_ms_ = 0;
  this->parent()->set_enabled(enabled);
  if (!enabled) {
    this->set_link_state_(LinkState::DISABLED);
    this->event_("BLE connection disabled (bike is free for phone/app)");
  } else {
    this->set_link_state_(this->bike_address_ ? LinkState::SEARCHING : LinkState::NO_BIKE);
    this->event_("BLE connection enabled");
  }
}

void ZeroBLE::set_learn_mode(bool on) {
  this->learn_mode_ = on;
  this->learn_started_ms_ = millis();
  if (on) {
    this->security_failures_ = 0;
    this->event_("Learn mode ON: switch on the bike, start pairing on the dash (menu > Bluetooth > Pairing: Yes)");
  } else {
    this->event_("Learn mode OFF");
  }
}

void ZeroBLE::submit_passkey(const std::string &code) {
  std::string digits;
  for (char c : code) {
    if (c >= '0' && c <= '9')
      digits.push_back(c);
  }
  if (digits.empty())
    return;
  if (digits.size() != 6) {
    this->event_("Pairing code must have 6 digits (got: %u)", (unsigned) digits.size());
    return;
  }
  const uint32_t passkey = strtoul(digits.c_str(), nullptr, 10);
  if (this->link_state_ == LinkState::WAIT_PASSKEY) {
    esp_err_t err = esp_ble_passkey_reply(this->parent()->get_remote_bda(), true, passkey);
    this->event_("Pairing code sent to bike (err=%d) - waiting for confirmation", err);
    this->set_link_state_(LinkState::SECURING);
    this->pre_passkey_.clear();
  } else {
    this->pre_passkey_ = digits;
    this->pre_passkey_ms_ = millis();
    this->event_("Pairing code stored - sent automatically if the bike asks for a code within 3 min");
  }
}

void ZeroBLE::confirm_numeric_comparison(bool accept) {
  if (!this->nc_pending_) {
    this->event_("No numeric comparison request pending");
    return;
  }
  this->nc_pending_ = false;
  esp_ble_confirm_reply(this->parent()->get_remote_bda(), accept);
  this->event_("Numeric comparison %s", accept ? "confirmed" : "rejected");
}

bool ZeroBLE::request_packet(uint16_t type) {
  if (!is_allowed_read(type)) {
    this->event_("Type %u is not an allowed read packet - NOT sending it", type);
    return false;
  }
  if (this->link_state_ != LinkState::READY) {
    this->event_("Not connected - request for type %u dropped", type);
    return false;
  }
  this->manual_queue_.push_back(type);
  ESP_LOGI(TAG, "Manual request for type %u (%s) queued", type, packet_name_(type));
  return true;
}

void ZeroBLE::probe_all() {
  if (this->link_state_ != LinkState::READY) {
    this->event_("Probe not possible - not connected");
    return;
  }
  for (auto t : ALLOWED_READS)
    this->manual_queue_.push_back(t);
  this->event_("Probe: %u read packets queued (responses in log / HA event)",
               (unsigned) (sizeof(ALLOWED_READS) / sizeof(ALLOWED_READS[0])));
}

void ZeroBLE::remove_bond() {
  if (this->bike_address_ == 0) {
    this->event_("No bike known - no bond to delete");
    return;
  }
  esp_bd_addr_t bda;
  for (int i = 0; i < 6; i++)
    bda[i] = (this->bike_address_ >> (40 - 8 * i)) & 0xFF;
  this->parent()->disconnect();
  esp_err_t err = esp_ble_remove_bond_device(bda);
  this->encrypted_ = false;
  PUBLISH_STATE(this->bonded_binary_sensor_, false);
  PUBLISH_STATE(this->bond_count_sensor_, (float) esp_ble_get_bond_device_num());
  this->event_("Bond deleted on the ESP (err=%d). To pair again, start pairing on the dash.", err);
}

void ZeroBLE::forget_bike() {
  this->remove_bond();
  uint64_t zero = 0;
  this->address_pref_.save(&zero);
  global_preferences->sync();
  this->set_bike_address_(0, false);
  this->event_("Bike forgotten. Enable learn mode to pair again.");
}

void ZeroBLE::reconnect() {
  this->event_("Reconnect requested");
  this->holdoff_until_ms_ = 0;
  this->security_failures_ = 0;
  if (this->parent()->connected() || this->link_state_ != LinkState::SEARCHING) {
    this->parent()->disconnect();
  }
  if (this->enabled_)
    this->parent()->set_enabled(true);
}

// ---------------------------------------------------------------------------------------------
// advertisement scan
// ---------------------------------------------------------------------------------------------
bool ZeroBLE::parse_device(const espbt::ESPBTDevice &device) {
  const uint64_t addr = device.address_uint64();
  bool svc = false;
  for (auto &uuid : device.get_service_uuids()) {
    if (uuid == espbt::ESPBTUUID::from_uint16(TIO_SERVICE_UUID16))
      svc = true;
  }
  auto name = device.get_name();
  // case-insensitive: the SR/F MY24 advertises "ZERO_xxxxx" (VIN tail), the manual writes "Zero_xxxxx"
  bool name_match = false;
  if (!this->name_prefix_.empty() && name.size() >= this->name_prefix_.size()) {
    name_match = strncasecmp(name.c_str(), this->name_prefix_.c_str(), this->name_prefix_.size()) == 0;
  }
  const bool is_bike = (addr == this->bike_address_ && addr != 0);
  if (!is_bike && !svc && !name_match)
    return false;

  const uint32_t now = millis();
  char abuf[20];
  addr_to_str(addr, abuf, sizeof(abuf));
  const bool oui_telit = ((addr >> 24) & 0xFFFFFF) == 0x008025;
  if (now - this->last_adv_log_ms_ > 15000 || this->last_adv_log_ms_ == 0 || this->learn_mode_) {
    this->last_adv_log_ms_ = now;
    ESP_LOGD(TAG, "Advertisement %s name='%s' rssi=%d addr_type=%u svc_FEFB=%s telit_oui=%s%s", abuf,
             name.empty() ? "" : std::string(name.c_str(), name.size()).c_str(), device.get_rssi(),
             (unsigned) device.get_address_type(), YESNO(svc), YESNO(oui_telit), is_bike ? " [paired bike]" : "");
  }

  if (is_bike) {
    if (this->learn_mode_) {
      this->learn_mode_ = false;
      this->security_failures_ = 0;
      this->event_("Learn mode: bike %s is already known - connecting (to pair again, 'Delete bond' first)",
                   abuf);
      if (this->holdoff_until_ms_ != 0 && this->enabled_) {
        this->holdoff_until_ms_ = 0;
        this->parent()->set_enabled(true);
      }
    }
    if (now - this->last_adv_rssi_publish_ms_ > 10000) {
      this->last_adv_rssi_publish_ms_ = now;
      PUBLISH_STATE(this->rssi_sensor_, (float) device.get_rssi());
    }
    return false;  // the ble_client does the actual connect
  }

  if (this->learn_mode_ && (svc || name_match)) {
    this->learn_mode_ = false;
    this->event_("Bike found: %s '%s' (RSSI %d) - address saved, connecting...", abuf,
                 name.empty() ? "?" : std::string(name.c_str(), name.size()).c_str(), device.get_rssi());
    if (this->parent()->connected())
      this->parent()->disconnect();
    this->set_bike_address_(addr, true);
    this->parent()->set_remote_addr_type(device.get_address_type());
    if (this->enabled_)
      this->set_link_state_(LinkState::SEARCHING);
  }
  return false;
}

// ---------------------------------------------------------------------------------------------
// session handling
// ---------------------------------------------------------------------------------------------
void ZeroBLE::reset_session_() {
  this->h_data_tx_ = this->h_data_rx_ = this->h_credits_rx_ = this->h_credits_tx_ = 0;
  this->h_mtu_rx_ = this->h_mtu_tx_ = 0;
  this->att_mtu_ = 23;
  this->tx_chunk_ = 20;
  this->encrypted_ = false;
  this->setup_step_ = 0;
  this->security_pending_ = false;
  this->nc_pending_ = false;
  this->ops_.clear();
  this->op_in_flight_ = false;
  this->tx_buf_.clear();
  this->parser_.clear();
  this->remote_credits_ = 0;
  this->local_credits_ = 0;
  this->inflight_type_ = 0;
  this->last_request_type_ = 0;
  this->poll_index_ = 0;
  this->declined_types_ = 0;
  this->manual_queue_.clear();
  this->connected_since_ms_ = 0;
  PUBLISH_STATE(this->remote_credits_sensor_, 0.0f);
  PUBLISH_STATE(this->local_credits_sensor_, 0.0f);
}

void ZeroBLE::on_connected_() {
  this->reset_session_();
  this->connections_++;
  this->connected_since_ms_ = millis();
  PUBLISH_STATE(this->connection_count_sensor_, (float) this->connections_);
  this->set_link_state_(LinkState::DISCOVERING);
  this->event_("GATT connected (#%" PRIu32 "), discovering services...", this->connections_);
}

void ZeroBLE::dump_gatt_() {
  const auto gattc_if = (esp_gatt_if_t) this->parent()->get_gattc_if();
  const uint16_t conn_id = this->parent()->get_conn_id();
  ESP_LOGI(TAG, "---- GATT dump %s ----", this->parent()->address_str());
  for (uint16_t offset = 0; offset < 32; offset++) {
    esp_gattc_service_elem_t svc;
    uint16_t count = 1;
    if (esp_ble_gattc_get_service(gattc_if, conn_id, nullptr, &svc, &count, offset) != ESP_GATT_OK || count == 0)
      break;
    char ubuf[espbt::UUID_STR_LEN];
    espbt::ESPBTUUID::from_uuid(svc.uuid).to_str(ubuf);
    ESP_LOGI(TAG, "Service %s  handles 0x%04X-0x%04X", ubuf, svc.start_handle, svc.end_handle);
    for (uint16_t coff = 0; coff < 32; coff++) {
      esp_gattc_char_elem_t chr;
      uint16_t ccount = 1;
      if (esp_ble_gattc_get_all_char(gattc_if, conn_id, svc.start_handle, svc.end_handle, &chr, &ccount, coff) !=
              ESP_GATT_OK ||
          ccount == 0)
        break;
      espbt::ESPBTUUID::from_uuid(chr.uuid).to_str(ubuf);
      const uint8_t p = chr.properties;
      ESP_LOGI(TAG, "   Char %s  handle 0x%04X  props 0x%02X [%s%s%s%s%s%s]", ubuf, chr.char_handle, p,
               (p & ESP_GATT_CHAR_PROP_BIT_READ) ? "R " : "", (p & ESP_GATT_CHAR_PROP_BIT_WRITE) ? "W " : "",
               (p & ESP_GATT_CHAR_PROP_BIT_WRITE_NR) ? "WnR " : "", (p & ESP_GATT_CHAR_PROP_BIT_NOTIFY) ? "N " : "",
               (p & ESP_GATT_CHAR_PROP_BIT_INDICATE) ? "I " : "", (p & ESP_GATT_CHAR_PROP_BIT_AUTH) ? "Auth " : "");
    }
  }
  ESP_LOGI(TAG, "---- End of GATT dump ----");
}

void ZeroBLE::on_services_discovered_() {
  if (this->gatt_dump_ && !this->first_gatt_dump_done_) {
    this->dump_gatt_();
    this->first_gatt_dump_done_ = true;
  }
  const auto svc = espbt::ESPBTUUID::from_uint16(TIO_SERVICE_UUID16);
  auto find = [this, &svc](const char *uuid, const char *label) -> uint16_t {
    auto *chr = this->parent()->get_characteristic(svc, espbt::ESPBTUUID::from_raw(uuid));
    if (chr == nullptr) {
      ESP_LOGW(TAG, "Characteristic %s (%s) not found", label, uuid);
      return 0;
    }
    ESP_LOGD(TAG, "Characteristic %s -> handle 0x%04X props 0x%02X", label, chr->handle, chr->properties);
    return chr->handle;
  };
  this->h_data_tx_ = find(UUID_DATA_TX, "UART TX (01)");
  this->h_data_rx_ = find(UUID_DATA_RX, "UART RX (02)");
  this->h_credits_rx_ = find(UUID_CREDITS_RX, "Local Credits (03)");
  this->h_credits_tx_ = find(UUID_CREDITS_TX, "Remote Credits (04)");
  this->h_mtu_rx_ = find(UUID_MTU_RX, "MTU RX (09)");
  this->h_mtu_tx_ = find(UUID_MTU_TX, "MTU TX (0A)");

  if (this->h_data_tx_ == 0 || this->h_data_rx_ == 0 || this->h_credits_rx_ == 0 || this->h_credits_tx_ == 0) {
    if (!this->first_gatt_dump_done_ || !this->gatt_dump_)
      this->dump_gatt_();
    this->first_gatt_dump_done_ = true;
    this->event_("Terminal I/O service 0xFEFB incomplete - check the GATT dump in the log");
    this->set_link_state_(LinkState::ERROR);
    this->node_state = espbt::ClientState::ESTABLISHED;
    this->block_for_(SECURITY_FAIL_HOLDOFF_MS, "due to a missing service");
    return;
  }
  this->start_security_();
}

void ZeroBLE::start_security_() {
  if (this->security_action_ == 0) {
    ESP_LOGW(TAG, "security_level=none: skipping encryption (for testing only)");
    this->start_tio_setup_();
    return;
  }
  if (this->encrypted_) {
    ESP_LOGD(TAG, "Link already encrypted");
    this->start_tio_setup_();
    return;
  }
  this->set_link_state_(LinkState::SECURING);
  this->security_pending_ = true;
  this->security_started_ms_ = millis();
  esp_err_t err =
      esp_ble_set_encryption(this->parent()->get_remote_bda(), static_cast<esp_ble_sec_act_t>(this->security_action_));
  ESP_LOGI(TAG, "esp_ble_set_encryption(action=%u) -> %d (no code needed with an existing bond, else pairing)",
           this->security_action_, err);
}

void ZeroBLE::on_security_done_(bool ok, int reason) {
  this->security_pending_ = false;
  PUBLISH_STATE(this->passkey_pending_binary_sensor_, false);
  PUBLISH_STATE(this->bond_count_sensor_, (float) esp_ble_get_bond_device_num());
  if (ok) {
    this->security_failures_ = 0;
    PUBLISH_STATE(this->bonded_binary_sensor_, true);
    this->check_bond_identity_();
    if (this->link_state_ == LinkState::SECURING || this->link_state_ == LinkState::WAIT_PASSKEY)
      this->start_tio_setup_();
    return;
  }
  this->event_("Encryption/pairing failed: 0x%02X %s", reason, smp_reason_str_(reason));
  this->set_link_state_(LinkState::ERROR);
  // do not hammer the bike with pairing attempts: wait 1, 2, 4, 8, then at most 16 min
  if (this->security_failures_ < 255)
    this->security_failures_++;
  uint32_t backoff = SECURITY_FAIL_HOLDOFF_MS << std::min<uint8_t>(this->security_failures_ - 1, 4);
  backoff = std::min<uint32_t>(backoff, 30u * 60u * 1000u);
  this->block_for_(backoff, "after a pairing failure");
}

void ZeroBLE::block_for_(uint32_t ms, const char *why) {
  this->holdoff_until_ms_ = millis() + ms;
  this->parent()->set_enabled(false);
  ESP_LOGI(TAG, "Connection blocked %s for %" PRIu32 " s ('Reconnect' lifts the block)", why, ms / 1000);
}

void ZeroBLE::check_bond_identity_() {
  const int n = esp_ble_get_bond_device_num();
  if (n <= 0)
    return;
  std::vector<esp_ble_bond_dev_t> list(n);
  int count = n;
  if (esp_ble_get_bond_device_list(&count, list.data()) != ESP_OK)
    return;
  bool found = false;
  uint64_t only = 0;
  for (int i = 0; i < count; i++) {
    uint64_t a = 0;
    for (int k = 0; k < 6; k++)
      a = (a << 8) | list[i].bd_addr[k];
    char buf[20];
    addr_to_str(a, buf, sizeof(buf));
    ESP_LOGD(TAG, "Bond %d: %s (key_mask 0x%02X)", i, buf, list[i].bond_key.key_mask);
    if (a == this->bike_address_)
      found = true;
    only = a;
  }
  if (!found && count == 1 && only != 0 && only != this->bike_address_) {
    char buf[20];
    addr_to_str(only, buf, sizeof(buf));
    this->event_("Bike uses identity address %s - adopted", buf);
    this->set_bike_address_(only, true);
  }
}

void ZeroBLE::start_tio_setup_() {
  this->set_link_state_(LinkState::SUBSCRIBING);
  this->ops_.clear();
  this->op_in_flight_ = false;
  // Order as in ZeroBLE: MTU TX (ind) -> remote credits (ind) -> data RX (notify) -> MTU RX write -> grant credits
  if (this->h_mtu_tx_)
    this->queue_op_(OpKind::REGISTER_NOTIFY, this->h_mtu_tx_, {}, "subscribe MTU TX (0A)");
  this->queue_op_(OpKind::REGISTER_NOTIFY, this->h_credits_tx_, {}, "subscribe Remote Credits (04)");
  this->queue_op_(OpKind::REGISTER_NOTIFY, this->h_data_rx_, {}, "subscribe UART RX (02)");
  // ZeroLogs (verified on this bike) does not write 09; ZeroBLE does. Off by default.
  if (this->h_mtu_rx_ && this->write_mtu_char_) {
    const uint16_t mtu = this->att_mtu_ > 3 ? this->att_mtu_ - 3 : 20;
    this->queue_op_(OpKind::WRITE_RSP, this->h_mtu_rx_, {(uint8_t) (mtu & 0xFF), (uint8_t) (mtu >> 8)},
                    "write MTU RX (09)");
  }
  this->queue_op_(OpKind::WRITE_RSP, this->h_credits_rx_, {this->initial_credits_}, "grant initial credits (03)");
  this->local_credits_ = this->initial_credits_;
  this->pump_ops_();
}

void ZeroBLE::on_tio_ready_() {
  this->set_link_state_(LinkState::READY);
  // all handles are stored, the parent may release its GATT cache now
  this->node_state = espbt::ClientState::ESTABLISHED;
  this->event_("Terminal I/O ready (ATT MTU %u, chunk %u, credits local %d / remote %" PRIu32 ")", this->att_mtu_,
               this->tx_chunk_, (int) this->local_credits_, this->remote_credits_);
  this->status_received_ = false;
  this->last_poll_ms_ = 0;
  this->send_request_(PKT_PROTOCOL_VERSION);
}

// ---------------------------------------------------------------------------------------------
// GATT operation queue
// ---------------------------------------------------------------------------------------------
void ZeroBLE::queue_op_(OpKind kind, uint16_t handle, std::vector<uint8_t> data, const char *label, bool front) {
  GattOp op{kind, handle, std::move(data), label};
  if (front && !this->ops_.empty()) {
    // never overtake an op that is already in flight (it is ops_[0])
    this->ops_.insert(this->ops_.begin() + (this->op_in_flight_ ? 1 : 0), std::move(op));
  } else {
    this->ops_.push_back(std::move(op));
  }
}

void ZeroBLE::pump_ops_() {
  if (this->op_in_flight_ || this->ops_.empty())
    return;
  if (this->link_state_ != LinkState::SUBSCRIBING && this->link_state_ != LinkState::READY)
    return;
  const uint32_t now = millis();
  if ((int32_t) (now - this->next_op_allowed_ms_) < 0)
    return;
  auto &op = this->ops_.front();
  const auto gattc_if = (esp_gatt_if_t) this->parent()->get_gattc_if();
  const uint16_t conn_id = this->parent()->get_conn_id();
  esp_err_t err = ESP_OK;
  switch (op.kind) {
    case OpKind::REGISTER_NOTIFY:
      err = this->parent()->register_for_notify(op.handle);
      break;
    case OpKind::WRITE_RSP:
      err = esp_ble_gattc_write_char(gattc_if, conn_id, op.handle, op.data.size(), op.data.data(),
                                     ESP_GATT_WRITE_TYPE_RSP, ESP_GATT_AUTH_REQ_NONE);
      break;
    case OpKind::WRITE_NO_RSP:
      err = esp_ble_gattc_write_char(gattc_if, conn_id, op.handle, op.data.size(), op.data.data(),
                                     ESP_GATT_WRITE_TYPE_NO_RSP, ESP_GATT_AUTH_REQ_NONE);
      break;
  }
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "GATT op '%s' (handle 0x%04X) could not be started: %d - retrying", op.label,
             op.handle, err);
    this->next_op_allowed_ms_ = now + 200;
    return;
  }
  if (op.kind != OpKind::WRITE_NO_RSP) {
    ESP_LOGD(TAG, "GATT op started: %s (handle 0x%04X, %u bytes)", op.label, op.handle, (unsigned) op.data.size());
  } else {
    ESP_LOGV(TAG, "TX chunk %u bytes, remote credits left %" PRIu32, (unsigned) op.data.size(),
             this->remote_credits_);
  }
  this->op_in_flight_ = true;
  this->op_started_ms_ = now;
}

void ZeroBLE::op_done_(const char *what, int status) {
  if (!this->op_in_flight_ || this->ops_.empty())
    return;
  const GattOp op = this->ops_.front();
  this->ops_.erase(this->ops_.begin());
  this->op_in_flight_ = false;
  if (status != ESP_GATT_OK) {
    const bool sec = status == ESP_GATT_INSUF_AUTHENTICATION || status == ESP_GATT_INSUF_ENCRYPTION ||
                     status == ESP_GATT_INSUF_AUTHORIZATION;
    this->event_("%s '%s' failed: status 0x%02X%s", what, op.label, status,
                 sec ? " (bike requires encryption/pairing!)" : "");
  } else if (op.kind != OpKind::WRITE_NO_RSP) {
    ESP_LOGD(TAG, "GATT op done: %s", op.label);
  }
  if (op.kind == OpKind::WRITE_NO_RSP) {
    this->next_op_allowed_ms_ = millis() + this->chunk_delay_ms_;
  }
  if (this->link_state_ == LinkState::SUBSCRIBING && this->ops_.empty()) {
    this->on_tio_ready_();
    return;
  }
  this->pump_tx_();
  this->pump_ops_();
}

// ---------------------------------------------------------------------------------------------
// TX path (credit based)
// ---------------------------------------------------------------------------------------------
void ZeroBLE::pump_tx_() {
  if (this->tx_buf_.empty() || this->remote_credits_ == 0 || this->h_data_tx_ == 0)
    return;
  if (this->link_state_ != LinkState::READY)
    return;
  for (auto &op : this->ops_) {
    if (op.kind == OpKind::WRITE_NO_RSP)
      return;  // one data chunk queued at a time so credit grants can interleave
  }
  const size_t n = std::min<size_t>(this->tx_chunk_, this->tx_buf_.size());
  std::vector<uint8_t> chunk(this->tx_buf_.begin(), this->tx_buf_.begin() + n);
  this->tx_buf_.erase(this->tx_buf_.begin(), this->tx_buf_.begin() + n);
  this->remote_credits_--;
  this->queue_op_(OpKind::WRITE_NO_RSP, this->h_data_tx_, std::move(chunk), "data");
  this->pump_ops_();
}

void ZeroBLE::send_request_(uint16_t type) {
  auto frame = proto::build_frame(type, nullptr, 0);
  if (this->hex_dump_)
    this->log_hex_("TX", frame.data(), frame.size(), false);
  ESP_LOGD(TAG, ">> Request type %u (%s), %u bytes, remote credits %" PRIu32, type, packet_name_(type),
           (unsigned) frame.size(), this->remote_credits_);
  if (this->remote_credits_ == 0)
    ESP_LOGD(TAG, "   (waiting for credits from the bike)");
  this->tx_buf_.insert(this->tx_buf_.end(), frame.begin(), frame.end());
  this->inflight_type_ = type;
  this->inflight_since_ms_ = millis();
  if (type != this->last_request_type_)
    this->last_request_type_ = type;
  this->pump_tx_();
}

void ZeroBLE::grant_credits_if_needed_() {
  const int32_t low_water = std::max<int32_t>(2, this->initial_credits_ / 4);
  if (this->local_credits_ > low_water)
    return;
  for (auto &op : this->ops_) {
    if (op.handle == this->h_credits_rx_)
      return;  // grant already queued
  }
  const int32_t grant = this->initial_credits_ - this->local_credits_;
  if (grant <= 0)
    return;
  ESP_LOGD(TAG, "Granting the bike %d credits (local left %d)", (int) grant, (int) this->local_credits_);
  this->local_credits_ += grant;
  this->queue_op_(OpKind::WRITE_RSP, this->h_credits_rx_, {(uint8_t) grant}, "grant credits (03)", true);
  this->pump_ops_();
}

// ---------------------------------------------------------------------------------------------
// RX path
// ---------------------------------------------------------------------------------------------
void ZeroBLE::on_rx_data_(const uint8_t *data, uint16_t len) {
  this->local_credits_--;
  if (this->local_credits_ < 0) {
    ESP_LOGW(TAG, "Bike sent data without credits (local %d)", (int) this->local_credits_);
  }
  ESP_LOGV(TAG, "RX notify %u bytes", len);
  this->rx_last_ms_ = millis();
  this->parser_.feed(data, len);
  this->grant_credits_if_needed_();
}

void ZeroBLE::on_parse_issue_(proto::ParseIssue issue, const uint8_t *data, size_t len, uint32_t a, uint32_t b) {
  switch (issue) {
    case proto::ParseIssue::RESYNC:
      this->resyncs_++;
      ESP_LOGW(TAG, "Resync: dropping %u bytes before the start marker", (unsigned) len);
      if (this->hex_dump_)
        this->log_hex_("Dropped", data, len, false);
      break;
    case proto::ParseIssue::BAD_LENGTH:
      this->resyncs_++;
      ESP_LOGW(TAG, "Implausible block count %" PRIu32 " - resync", a);
      break;
    case proto::ParseIssue::CRC_ERROR: {
      this->crc_errors_++;
      ESP_LOGW(TAG, "CRC error: calculated %08" PRIX32 ", received %08" PRIX32, a, b);
      // diagnose Gen2-style layout (end marker before CRC)
      if (len >= 8 && memcmp(data + len - 8, proto::MAGIC_END, 4) == 0) {
        ESP_LOGW(TAG, "  Note: end marker comes BEFORE the CRC (Gen2 layout?)");
      }
      this->log_hex_("CRC-error frame", data, len, false);
      break;
    }
    case proto::ParseIssue::MISSING_END:
      ESP_LOGW(TAG, "End marker missing but CRC is correct - frame accepted");
      break;
    case proto::ParseIssue::OVERFLOW_DROP:
      this->resyncs_++;
      ESP_LOGW(TAG, "RX buffer overflow, %u bytes dropped", (unsigned) len);
      break;
  }
}

void ZeroBLE::log_hex_(const char *prefix, const uint8_t *data, size_t len, bool mask_status) {
  char line[LOG_CHUNK * 3 + 1];
  for (size_t off = 0; off < len; off += LOG_CHUNK) {
    const size_t n = std::min(LOG_CHUNK, len - off);
    size_t w = 0;
    for (size_t i = 0; i < n; i++) {
      const size_t idx = off + i;
      if (mask_status && idx >= STATUS_MASK_FROM && idx <= STATUS_MASK_TO) {
        line[w++] = 'x';
        line[w++] = 'x';
      } else {
        snprintf(line + w, 3, "%02X", data[idx]);
        w += 2;
      }
      line[w++] = ' ';
    }
    line[w ? w - 1 : 0] = '\0';
    ESP_LOGI(TAG, "%s [%3u] %s", prefix, (unsigned) off, line);
  }
}

void ZeroBLE::count_packet_type_(uint16_t type) {
  for (size_t i = 0; i < this->stat_types_.size(); i++) {
    if (this->stat_counts_[i] != 0 && this->stat_types_[i] == type) {
      this->stat_counts_[i]++;
      return;
    }
  }
  for (size_t i = 0; i < this->stat_types_.size(); i++) {
    if (this->stat_counts_[i] == 0) {
      this->stat_types_[i] = type;
      this->stat_counts_[i] = 1;
      return;
    }
  }
}

void ZeroBLE::handle_packet_(uint16_t type, uint16_t counter, const uint8_t *payload, size_t len) {
  const uint32_t now = millis();
  this->frames_ok_++;
  this->last_packet_ms_ = now;
  this->count_packet_type_(type);
  const bool mask = this->mask_sensitive_ && type == PKT_STATUS;
  ESP_LOGD(TAG, "<< Packet type %u (%s), counter %u, payload %u bytes", type, packet_name_(type), counter,
           (unsigned) len);
  if (this->hex_dump_ ||
      (type != PKT_STATUS && type != PKT_LIVE_DATA && type != PKT_ACK && type != PKT_PROTOCOL_VERSION))
    this->log_hex_(packet_name_(type), payload, len, mask);

  // text sensor with the last packet (masked)
  if (this->last_packet_text_sensor_ != nullptr) {
    char buf[256];
    int w = snprintf(buf, sizeof(buf), "T%u L%u:", type, (unsigned) len);
    const size_t n = std::min(len, TEXT_HEX_MAX_BYTES);
    for (size_t i = 0; i < n && w < (int) sizeof(buf) - 4; i++) {
      if (mask && i >= STATUS_MASK_FROM && i <= STATUS_MASK_TO)
        w += snprintf(buf + w, sizeof(buf) - w, " xx");
      else
        w += snprintf(buf + w, sizeof(buf) - w, " %02X", payload[i]);
    }
    if (len > n && w < (int) sizeof(buf) - 4)
      snprintf(buf + w, sizeof(buf) - w, " ..");
    this->last_packet_text_sensor_->publish_state(buf);
  }

  // automation trigger (raw, masked if requested)
  if (!this->packet_triggers_.empty()) {
    std::vector<uint8_t> copy(payload, payload + len);
    if (mask) {
      for (size_t i = STATUS_MASK_FROM; i <= STATUS_MASK_TO && i < copy.size(); i++)
        copy[i] = 0;
    }
    for (auto *t : this->packet_triggers_)
      t->trigger(type, copy);
  }

  // request/response bookkeeping
  static uint8_t resend_count = 0;
  if (type == PKT_RESEND) {
    if (this->last_request_type_ != 0 && resend_count < MAX_RESENDS) {
      resend_count++;
      ESP_LOGW(TAG, "Bike requests a resend -> sending type %u again (%u/%u)", this->last_request_type_,
               resend_count, MAX_RESENDS);
      this->send_request_(this->last_request_type_);
    } else {
      const uint16_t t = this->last_request_type_;
      if (t < 32)
        this->declined_types_ |= 1u << t;
      this->event_("Bike keeps requesting a resend for type %u - giving up, not polled again until reconnect", t);
      this->inflight_type_ = 0;
      resend_count = 0;
    }
    return;
  }
  if (this->inflight_type_ != 0 && type != this->inflight_type_ && type != PKT_ACK) {
    ESP_LOGD(TAG, "Got response type %u to request %u (unsolicited or mismatched)", type, this->inflight_type_);
  }
  resend_count = 0;
  this->inflight_type_ = 0;

  switch (type) {
    case PKT_PROTOCOL_VERSION:
      this->handle_protocol_version_(payload, len);
      break;
    case PKT_STATUS:
      this->handle_status_(payload, len);
      break;
    case PKT_LIVE_DATA:
      this->handle_live_data_(payload, len);
      break;
    case PKT_CHARGE_CONFIG:
      this->handle_charge_config_(payload, len);
      break;
    case PKT_RANGE_ESTIMATION:
      this->handle_range_estimation_(payload, len);
      break;
    case PKT_ACK:
      ESP_LOGD(TAG, "ACK from bike");
      break;
    default:
      ESP_LOGI(TAG, "Type %u (%s) not decoded - raw data above", type, packet_name_(type));
      break;
  }
}

void ZeroBLE::handle_protocol_version_(const uint8_t *p, size_t len) {
  proto::Version v;
  if (!proto::decode_version(p, len, v)) {
    ESP_LOGW(TAG, "ProtocolVersion too short (%u)", (unsigned) len);
    return;
  }
  char buf[48];
  snprintf(buf, sizeof(buf), "%u.%u.%u (raw %02X %02X %02X %02X)", v.major, v.minor, v.patch, v.raw0, v.major,
           v.minor, v.patch);
  PUBLISH_STATE(this->protocol_version_text_sensor_, buf);
  this->event_("Protocol version %u.%u.%u", v.major, v.minor, v.patch);
  if (v.major < 29)
    ESP_LOGW(TAG, "Protocol major %u < 29 (ZeroNavBridge requires >= 29) - layouts may differ", v.major);
}

void ZeroBLE::handle_status_(const uint8_t *p, size_t len) {
  proto::Status s;
  if (!proto::decode_status(p, len, s)) {
    ESP_LOGW(TAG, "Status packet shorter than expected (%u < %u) - not decoded", (unsigned) len,
             (unsigned) proto::STATUS_MIN_LEN);
    this->log_hex_("Status(short)", p, len, this->mask_sensitive_);
    return;
  }
  ESP_LOGI(TAG,
           "Status: SoC %u %%, plugged in %s, charging %s, ready %s, charge power %.0f W, time remaining %u min "
           "[b51=%02X b52=%02X b56=%02X]",
           s.soc, YESNO(s.charger_connected), YESNO(s.charging), YESNO(s.ready), s.charge_power_w, s.charge_minutes,
           s.b51, s.b52, s.b56);
  // Extended Range Charging (Cypher Store) reports up to about 110 %
  if (s.soc > 120) {
    ESP_LOGW(TAG, "SoC %u implausible - check the packet layout (enable the hex dump)", s.soc);
  } else {
    this->update_soc_(s.soc);
    if (std::isnan(this->persisted_.soc) || (int) this->persisted_.soc != (int) s.soc) {
      this->persisted_.soc = s.soc;
      this->mark_persist_();
    }
  }
  if (s.vin != this->last_vin_) {
    this->last_vin_ = s.vin;
    PUBLISH_STATE(this->vin_text_sensor_, s.vin);
    snprintf(this->persisted_.vin, sizeof(this->persisted_.vin), "%s", s.vin.c_str());
    this->mark_persist_();
  }
  const std::string full_model = s.manufacturer.empty() ? s.model : s.manufacturer + " " + s.model;
  if (full_model != this->last_model_) {
    this->last_model_ = full_model;
    PUBLISH_STATE(this->model_text_sensor_, full_model);
    snprintf(this->persisted_.model, sizeof(this->persisted_.model), "%s", full_model.c_str());
    this->mark_persist_();
    this->event_("Bike: %s (VIN %s)", full_model.c_str(), s.vin.c_str());
  }
  if (s.charging && !this->charging_)
    this->event_("Charging detected");
  if (!s.charging && this->charging_)
    this->event_("Charging finished/paused");
  if (!s.charging && (this->charging_ || this->not_charging_since_ms_ == 0))
    this->not_charging_since_ms_ = millis();
  this->charging_ = s.charging;
  this->plugged_in_ = s.charger_connected;
  this->status_received_ = true;
  PUBLISH_STATE(this->plugged_in_binary_sensor_, s.charger_connected);
  PUBLISH_STATE(this->charging_binary_sensor_, s.charging);
  PUBLISH_STATE(this->ready_binary_sensor_, s.ready);
  PUBLISH_STATE(this->charge_power_sensor_, s.charge_power_w);
  PUBLISH_STATE(this->charge_time_remaining_sensor_, (float) s.charge_minutes);
}

void ZeroBLE::handle_live_data_(const uint8_t *p, size_t len) {
  proto::Live l;
  if (!proto::decode_live(p, len, l)) {
    ESP_LOGW(TAG, "LiveData shorter than expected (%u < %u)", (unsigned) len, (unsigned) proto::LIVE_MIN_LEN);
    this->log_hex_("LiveData(short)", p, len, false);
    return;
  }
  ESP_LOGD(TAG,
           "LiveData: odo %.1f km, consumed(raw) %" PRId32 ", consumption(raw) %d, %.2f km/h, lean %.1f deg, "
           "power(raw) %d, torque(raw) %" PRId32 ", regen(raw) %" PRId32 "/%" PRId32 ", SoC %u",
           l.odometer_km(), l.consumed, l.consumption, l.speed_kmh(), l.lean_deg(), l.power, l.torque, l.regen,
           l.regen_brake, l.soc);
  if (l.odo_raw != 0 && l.odo_raw != 0xFFFFFFFFu) {
    PUBLISH_STATE(this->odometer_sensor_, l.odometer_km());
    if (std::isnan(this->persisted_.odometer_km) || std::fabs(this->persisted_.odometer_km - l.odometer_km()) >= 1.0f) {
      this->persisted_.odometer_km = l.odometer_km();
      this->mark_persist_();
    }
  }
  PUBLISH_STATE(this->speed_sensor_, l.speed_kmh());
  PUBLISH_STATE(this->lean_angle_sensor_, l.lean_deg());
  PUBLISH_STATE(this->energy_consumed_raw_sensor_, (float) l.consumed);
  PUBLISH_STATE(this->consumption_raw_sensor_, (float) l.consumption);
  PUBLISH_STATE(this->power_raw_sensor_, (float) l.power);
  PUBLISH_STATE(this->torque_raw_sensor_, (float) l.torque);
  PUBLISH_STATE(this->regen_raw_sensor_, (float) l.regen);
  PUBLISH_STATE(this->regen_brake_raw_sensor_, (float) l.regen_brake);
  if (l.lat_raw != 0 || l.lon_raw != 0) {
    PUBLISH_STATE(this->latitude_sensor_, (float) l.lat_deg());
    PUBLISH_STATE(this->longitude_sensor_, (float) l.lon_deg());
  }
  if (l.soc <= 120) {
    if (!std::isnan(this->soc_) && (int) l.soc != (int) this->soc_)
      ESP_LOGD(TAG, "SoC LiveData %u vs Status %.0f", l.soc, this->soc_);
    if (!this->status_received_) {
      this->update_soc_(l.soc);
    }
  }
}

void ZeroBLE::handle_charge_config_(const uint8_t *p, size_t len) {
  proto::ChargeConfig cc;
  if (!proto::decode_charge_config(p, len, cc)) {
    ESP_LOGW(TAG, "ChargeConfig too short (%u)", (unsigned) len);
    return;
  }
  char buf[120];
  snprintf(buf, sizeof(buf), "active=%u storage_mode=%u target=%u%% over_charge=%u recurring=%u override=%u",
           cc.active, cc.storage_mode, cc.target, cc.over_charge, cc.recurring, cc.override_);
  ESP_LOGI(TAG, "ChargeConfig: %s", buf);
  PUBLISH_STATE(this->charge_config_text_sensor_, buf);
  if (cc.target <= 100) {
    PUBLISH_STATE(this->charge_target_sensor_, (float) cc.target);
    if (this->persisted_.charge_target != (float) cc.target) {
      this->persisted_.charge_target = cc.target;
      this->mark_persist_();
    }
  }
}

void ZeroBLE::handle_range_estimation_(const uint8_t *p, size_t len) {
  proto::RangeFactors f{};
  if (!proto::decode_range_factors(p, len, f)) {
    ESP_LOGW(TAG, "RangeEstimation (%u bytes) not usable - keeping the built-in factors", (unsigned) len);
    this->log_hex_("RangeEstimation", p, len, false);
    return;
  }
  if (!this->range_factors_from_bike_ || !proto::range_factors_equal(f, this->range_factors_)) {
    if (proto::range_factors_equal(f, proto::DEFAULT_RANGE_FACTORS)) {
      ESP_LOGI(TAG, "RangeEstimation: factors match the built-in values");
    } else {
      ESP_LOGW(TAG,
               "RangeEstimation: factors differ from the built-in values, using the bike's - route %u/%u/%u/%u/%u, "
               "capacity %u/%u/%u, style %u/%u, temp %u/%u/%u, terrain %u/%u",
               f.route[0], f.route[1], f.route[2], f.route[3], f.route[4], f.capacity[0], f.capacity[1],
               f.capacity[2], f.ride_style[0], f.ride_style[1], f.temp[0], f.temp[1], f.temp[2], f.terrain[0],
               f.terrain[1]);
    }
  }
  this->range_factors_ = f;
  this->range_factors_from_bike_ = true;
  this->publish_range_();
}

void ZeroBLE::update_soc_(float soc) {
  this->soc_ = soc;
  PUBLISH_STATE(this->state_of_charge_sensor_, soc);
  this->publish_range_();
}

void ZeroBLE::publish_range_() {
  const double mi = proto::estimate_range_miles(this->soc_, this->range_factors_, this->range_route_,
                                                this->range_style_, this->range_temp_, this->range_terrain_);
  if (std::isnan(mi))
    return;
  this->range_km_ = (float) (mi * proto::KM_PER_MILE);
  PUBLISH_STATE(this->range_sensor_, this->range_km_);
}

void ZeroBLE::set_range_route(uint8_t i) {
  if (i > static_cast<uint8_t>(proto::RangeRoute::CITY_FREEWAY))
    return;
  this->range_route_ = static_cast<proto::RangeRoute>(i);
  this->publish_range_();
}

void ZeroBLE::set_range_ride_style(uint8_t i) {
  if (i > static_cast<uint8_t>(proto::RideStyle::AGGRESSIVE))
    return;
  this->range_style_ = static_cast<proto::RideStyle>(i);
  this->publish_range_();
}

void ZeroBLE::set_range_temperature(uint8_t i) {
  if (i > static_cast<uint8_t>(proto::RangeTemp::WARM))
    return;
  this->range_temp_ = static_cast<proto::RangeTemp>(i);
  this->publish_range_();
}

void ZeroBLE::set_range_terrain(uint8_t i) {
  if (i > static_cast<uint8_t>(proto::Terrain::HILL))
    return;
  this->range_terrain_ = static_cast<proto::Terrain>(i);
  this->publish_range_();
}

// ---------------------------------------------------------------------------------------------
// polling / periodic work
// ---------------------------------------------------------------------------------------------
void ZeroBLE::poll_tick_() {
  const uint32_t now = millis();
  if (this->inflight_type_ != 0 || !this->tx_buf_.empty())
    return;
  if (!this->manual_queue_.empty()) {
    const uint16_t t = this->manual_queue_.front();
    this->manual_queue_.erase(this->manual_queue_.begin());
    this->send_request_(t);
    return;
  }
  // cycle: Status, LiveData [, ChargeConfig, RangeEstimation]
  static constexpr uint16_t BASE_CYCLE[] = {PKT_STATUS, PKT_LIVE_DATA};
  static constexpr uint16_t EXT_CYCLE[] = {PKT_STATUS, PKT_LIVE_DATA, PKT_CHARGE_CONFIG, PKT_RANGE_ESTIMATION};
  const uint16_t *cycle = this->extended_polling_ ? EXT_CYCLE : BASE_CYCLE;
  const uint8_t cycle_len = this->extended_polling_ ? 4 : 2;
  if (this->poll_index_ >= cycle_len)
    this->poll_index_ = 0;
  if (this->poll_index_ == 0) {
    if (this->last_poll_ms_ != 0 && now - this->last_poll_ms_ < this->poll_interval_ms_)
      return;
    this->last_poll_ms_ = now;
  }
  // skip types the bike declined during this connection (e.g. 27 on the 2024 SR/F)
  while (this->poll_index_ < cycle_len && this->is_declined_(cycle[this->poll_index_]))
    this->poll_index_++;
  if (this->poll_index_ >= cycle_len) {
    this->poll_index_ = 0;
    return;
  }
  const uint16_t t = cycle[this->poll_index_];
  this->poll_index_ = (this->poll_index_ + 1) % cycle_len;
  this->send_request_(t);
}

void ZeroBLE::publish_debug_summary() {
  const uint32_t now = millis();
  PUBLISH_STATE(this->frames_ok_sensor_, (float) this->frames_ok_);
  PUBLISH_STATE(this->crc_errors_sensor_, (float) this->crc_errors_);
  PUBLISH_STATE(this->resyncs_sensor_, (float) this->resyncs_);
  PUBLISH_STATE(this->remote_credits_sensor_, (float) this->remote_credits_);
  PUBLISH_STATE(this->local_credits_sensor_, (float) this->local_credits_);
  PUBLISH_STATE(this->last_packet_age_sensor_,
                this->last_packet_ms_ ? (now - this->last_packet_ms_) / 1000.0f : NAN);
  PUBLISH_STATE(this->bond_count_sensor_, (float) esp_ble_get_bond_device_num());
  if (this->packet_stats_text_sensor_ != nullptr) {
    char buf[200];
    int w = 0;
    buf[0] = '\0';
    for (size_t i = 0; i < this->stat_types_.size() && w < (int) sizeof(buf) - 16; i++) {
      if (this->stat_counts_[i] == 0)
        continue;
      w += snprintf(buf + w, sizeof(buf) - w, "%s%u:%" PRIu32, w ? " " : "", this->stat_types_[i],
                    this->stat_counts_[i]);
    }
    this->packet_stats_text_sensor_->publish_state(w ? buf : "-");
  }
}

void ZeroBLE::loop() {
  const uint32_t now = millis();

  // the base client clears its address when a connect attempt is aborted in DISCOVERED state
  if (this->bike_address_ != 0 && this->parent()->get_address() == 0)
    this->parent()->set_address(this->bike_address_);

  if (this->learn_mode_ && now - this->learn_started_ms_ > this->learn_timeout_ms_) {
    this->learn_mode_ = false;
    this->event_("Learn mode ended (timeout, no bike found)");
  }

  if (this->holdoff_until_ms_ != 0 && (int32_t) (now - this->holdoff_until_ms_) >= 0) {
    this->holdoff_until_ms_ = 0;
    if (this->enabled_) {
      this->parent()->set_enabled(true);
      if (this->link_state_ != LinkState::READY)
        this->set_link_state_(this->bike_address_ ? LinkState::SEARCHING : LinkState::NO_BIKE);
      ESP_LOGI(TAG, "Block period over - connections allowed again");
    }
  }

  if (this->security_pending_ && now - this->security_started_ms_ > this->security_timeout_ms_) {
    this->security_pending_ = false;
    this->event_("Encryption/pairing timed out after %" PRIu32 " s", this->security_timeout_ms_ / 1000);
    this->on_security_done_(false, ESP_AUTH_SMP_RSP_TIMEOUT);
  }

  const uint32_t op_timeout = (!this->ops_.empty() && this->ops_.front().kind == OpKind::WRITE_NO_RSP)
                                  ? 1000
                                  : this->step_timeout_ms_;
  if (this->op_in_flight_ && now - this->op_started_ms_ > op_timeout) {
    ESP_LOGW(TAG, "No response to GATT op '%s' after %" PRIu32 " ms",
             this->ops_.empty() ? "?" : this->ops_.front().label, op_timeout);
    this->op_done_("Timeout", -1);
  }
  this->pump_ops_();

  if (this->inflight_type_ != 0 && now - this->inflight_since_ms_ > this->request_timeout_ms_) {
    ESP_LOGW(TAG, "No response to type %u (%s) after %" PRIu32 " ms (remote credits %" PRIu32 ", TX buffer %u)",
             this->inflight_type_, packet_name_(this->inflight_type_), this->request_timeout_ms_,
             this->remote_credits_, (unsigned) this->tx_buf_.size());
    this->inflight_type_ = 0;
    if (this->remote_credits_ == 0 && !this->tx_buf_.empty()) {
      ESP_LOGW(TAG, "Bike has not granted any send credits - request dropped");
      this->tx_buf_.clear();
    }
  }

  if (this->parser_.buffered() > 0 && now - this->rx_last_ms_ > 3000) {
    ESP_LOGW(TAG, "Incomplete frame (%u bytes) dropped", (unsigned) this->parser_.buffered());
    if (this->hex_dump_)
      this->log_hex_("Fragment", this->parser_.buffer().data(), this->parser_.buffered(), false);
    this->parser_.clear();
    this->resyncs_++;
  }

  if (this->link_state_ == LinkState::READY) {
    this->poll_tick_();
    if (now - this->last_rssi_read_ms_ > RSSI_INTERVAL_MS) {
      this->last_rssi_read_ms_ = now;
      esp_ble_gap_read_rssi(this->parent()->get_remote_bda());
    }
    if (this->idle_release_ms_ > 0 && this->status_received_ && !this->charging_ && !this->plugged_in_ &&
        this->not_charging_since_ms_ != 0 && now - this->not_charging_since_ms_ > this->idle_release_ms_ &&
        now - this->connected_since_ms_ > this->idle_release_ms_) {
      this->event_("Not charging for %" PRIu32 " min - releasing BLE for %" PRIu32 " min",
                   this->idle_release_ms_ / 60000, this->reconnect_holdoff_ms_ / 60000);
      this->not_charging_since_ms_ = 0;
      this->block_for_(this->reconnect_holdoff_ms_, "(idle release)");
    }
  }

  this->persist_tick_();

  static uint32_t last_summary = 0;
  if (now - last_summary > SUMMARY_INTERVAL_MS) {
    last_summary = now;
    this->publish_debug_summary();
  }
}

// ---------------------------------------------------------------------------------------------
// BLE events
// ---------------------------------------------------------------------------------------------
void ZeroBLE::gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                                  esp_ble_gattc_cb_param_t *param) {
  switch (event) {
    case ESP_GATTC_CONNECT_EVT:
      this->set_link_state_(LinkState::CONNECTING);
      break;

    case ESP_GATTC_OPEN_EVT:
      if (param->open.status == ESP_GATT_OK) {
        this->on_connected_();
      } else {
        this->event_("Connection attempt failed (status 0x%02X)", param->open.status);
      }
      break;

    case ESP_GATTC_CFG_MTU_EVT:
      if (param->cfg_mtu.status == ESP_GATT_OK) {
        this->att_mtu_ = param->cfg_mtu.mtu;
        this->tx_chunk_ = this->att_mtu_ > 3 ? this->att_mtu_ - 3 : 20;
        ESP_LOGD(TAG, "ATT MTU %u -> TX chunk %u", this->att_mtu_, this->tx_chunk_);
      }
      break;

    case ESP_GATTC_SEARCH_CMPL_EVT:
      if (param->search_cmpl.status != ESP_GATT_OK) {
        this->event_("Service discovery failed (0x%02X)", param->search_cmpl.status);
        break;
      }
      this->on_services_discovered_();
      break;

    case ESP_GATTC_REG_FOR_NOTIFY_EVT:
      if (param->reg_for_notify.status != ESP_GATT_OK) {
        ESP_LOGW(TAG, "register_for_notify handle 0x%04X failed: %d", param->reg_for_notify.handle,
                 param->reg_for_notify.status);
        if (this->op_in_flight_ && !this->ops_.empty() && this->ops_.front().kind == OpKind::REGISTER_NOTIFY)
          this->op_done_("Notify registration", param->reg_for_notify.status);
      }
      // success: the parent now writes the CCCD -> completion arrives as WRITE_DESCR_EVT
      break;

    case ESP_GATTC_WRITE_DESCR_EVT:
      if (param->write.conn_id != this->parent()->get_conn_id())
        break;
      if (this->op_in_flight_ && !this->ops_.empty() && this->ops_.front().kind == OpKind::REGISTER_NOTIFY)
        this->op_done_("CCCD", param->write.status);
      break;

    case ESP_GATTC_WRITE_CHAR_EVT:
      if (param->write.conn_id != this->parent()->get_conn_id())
        break;
      if (this->op_in_flight_ && !this->ops_.empty() && this->ops_.front().kind != OpKind::REGISTER_NOTIFY)
        this->op_done_("Write", param->write.status);
      break;

    case ESP_GATTC_NOTIFY_EVT: {
      if (param->notify.conn_id != this->parent()->get_conn_id())
        break;
      const uint16_t h = param->notify.handle;
      const uint8_t *v = param->notify.value;
      const uint16_t n = param->notify.value_len;
      if (h == this->h_data_rx_ && h != 0) {
        this->on_rx_data_(v, n);
      } else if (h == this->h_credits_tx_ && h != 0) {
        uint32_t c = 0;
        for (uint16_t i = 0; i < n && i < 2; i++)
          c |= uint32_t(v[i]) << (8 * i);
        if (n >= 1)
          c = v[0];  // Terminal I/O: one byte of credits
        this->remote_credits_ += c;
        ESP_LOGD(TAG, "Bike grants %" PRIu32 " send credits (now %" PRIu32 ")", c, this->remote_credits_);
        this->pump_tx_();
      } else if (h == this->h_mtu_tx_ && h != 0) {
        if (n >= 2) {
          const uint16_t m = proto::le16(v);
          const uint16_t att_limit = this->att_mtu_ > 3 ? this->att_mtu_ - 3 : 20;
          if (m > 0)
            this->tx_chunk_ = std::min(m, att_limit);
          ESP_LOGD(TAG, "Bike reports packet size %u -> TX chunk %u", m, this->tx_chunk_);
        }
      } else {
        ESP_LOGD(TAG, "Notify from unknown handle 0x%04X (%u bytes)", h, n);
        if (this->hex_dump_)
          this->log_hex_("Notify?", v, n, false);
      }
      break;
    }

    case ESP_GATTC_DISCONNECT_EVT:
      this->event_("Disconnected (reason 0x%02X)", param->disconnect.reason);
      break;

    case ESP_GATTC_CLOSE_EVT: {
      const bool was_ready = this->link_state_ == LinkState::READY;
      if (this->persist_dirty_)
        this->last_persist_ms_ = 0;  // write the latest values right away
      this->reset_session_();
      PUBLISH_STATE(this->connected_binary_sensor_, false);
      if (!this->enabled_) {
        this->set_link_state_(LinkState::DISABLED);
      } else if (this->link_state_ != LinkState::ERROR || was_ready) {
        this->set_link_state_(this->bike_address_ ? LinkState::SEARCHING : LinkState::NO_BIKE);
      }
      break;
    }

    default:
      break;
  }
}

void ZeroBLE::gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
  switch (event) {
    case ESP_GAP_BLE_SEC_REQ_EVT:
      if (!this->parent()->check_addr(param->ble_security.ble_req.bd_addr))
        return;
      ESP_LOGI(TAG, "Bike requests security (SEC_REQ) - accepting");
      break;

    case ESP_GAP_BLE_PASSKEY_REQ_EVT: {
      if (!this->parent()->check_addr(param->ble_security.ble_req.bd_addr))
        return;
      this->passkey_requested_ms_ = millis();
      if (!this->pre_passkey_.empty() && millis() - this->pre_passkey_ms_ < PASSKEY_PREENTRY_VALID_MS) {
        const uint32_t pk = strtoul(this->pre_passkey_.c_str(), nullptr, 10);
        esp_ble_passkey_reply(param->ble_security.ble_req.bd_addr, true, pk);
        this->pre_passkey_.clear();
        this->event_("Bike asks for the code - sent the pre-entered code");
        break;
      }
      this->set_link_state_(LinkState::WAIT_PASSKEY);
      this->event_("PAIRING: enter the code from the dash in HA now (field 'Pairing code', about 30 s)");
      break;
    }

    case ESP_GAP_BLE_PASSKEY_NOTIF_EVT:
      if (!this->parent()->check_addr(param->ble_security.key_notif.bd_addr))
        return;
      this->event_("ESP displays passkey %06" PRIu32 " (should not happen with keyboard_only)",
                   param->ble_security.key_notif.passkey);
      break;

    case ESP_GAP_BLE_NC_REQ_EVT:
      if (!this->parent()->check_addr(param->ble_security.key_notif.bd_addr))
        return;
      this->nc_pending_ = true;
      this->event_("Numeric comparison: %06" PRIu32 " - same as on the dash? Press 'Confirm pairing'",
                   param->ble_security.key_notif.passkey);
      break;

    case ESP_GAP_BLE_AUTH_CMPL_EVT: {
      if (!this->parent()->check_addr(param->ble_security.auth_cmpl.bd_addr))
        return;
      const auto &ac = param->ble_security.auth_cmpl;
      if (ac.success) {
        this->encrypted_ = true;
        this->event_("Link encrypted (auth_mode 0x%02X, stored bonds: %d)", ac.auth_mode,
                     esp_ble_get_bond_device_num());
        this->on_security_done_(true, 0);
      } else {
        this->on_security_done_(false, ac.fail_reason);
      }
      break;
    }

    case ESP_GAP_BLE_READ_RSSI_COMPLETE_EVT:
      if (!this->parent()->check_addr(param->read_rssi_cmpl.remote_addr))
        return;
      if (param->read_rssi_cmpl.status == ESP_BT_STATUS_SUCCESS && param->read_rssi_cmpl.rssi != 127)
        PUBLISH_STATE(this->rssi_sensor_, (float) param->read_rssi_cmpl.rssi);
      break;

    default:
      break;
  }
}

}  // namespace esphome::zero_ble

#endif  // USE_ESP32
