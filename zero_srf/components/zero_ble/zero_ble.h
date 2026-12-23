#pragma once

// Zero Motorcycles Gen3 (Cypher III: SR/F, SR/S, SR, DSR/X, S/DS/DSR MY24+) BLE bridge for ESPHome.
//
// Transport : Telit/Stollmann "Terminal I/O" serial-over-BLE service 0xFEFB with credit based flow control
// Framing   : F1 F2 F4 F8 | u32 blocks | u16 type | u16 counter | payload (blocks*4) | CRC32 (LE) | F8 F4 F2 F1
// Sources   : Belkaar/ZeroBLE (Android lib used by ZeroNavBridge), zerologs.bike/learn/bluetooth-protocol
//
// Everything that is not confirmed is logged in detail (hex dumps, GATT dump, SMP/pairing events,
// credit accounting) so the protocol can be verified on the real bike.

#ifdef USE_ESP32

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include <esp_gap_ble_api.h>
#include <esp_gattc_api.h>

#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/preferences.h"
#include "esphome/components/ble_client/ble_client.h"
#include "esphome/components/esp32_ble_tracker/esp32_ble_tracker.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "zero_protocol.h"

namespace esphome::zero_ble {

namespace espbt = esphome::esp32_ble_tracker;

/// Link/handshake state, exposed to YAML (LED logic) and as a text sensor.
enum class LinkState : uint8_t {
  DISABLED = 0,   ///< BLE disabled via switch
  NO_BIKE,        ///< no bike address known yet (turn on learn mode)
  SEARCHING,      ///< address known, waiting for advertisements / connection
  CONNECTING,     ///< GATT open in progress
  DISCOVERING,    ///< service discovery
  SECURING,       ///< encryption / pairing running
  WAIT_PASSKEY,   ///< bike shows a 6-digit code, waiting for user input
  SUBSCRIBING,    ///< Terminal I/O setup (CCCDs, MTU, credits)
  READY,          ///< protocol up, polling
  ERROR,          ///< last handshake failed (see last event)
};

/// Packet types (Gen3). Only types documented as *reads* are ever sent by this component.
enum PacketType : uint16_t {
  PKT_PROTOCOL_VERSION = 1,
  PKT_RESEND = 2,
  PKT_STATUS = 3,
  PKT_POWER_PACK = 4,
  PKT_BATTERY_STATUS = 5,
  PKT_MAIN_BOARD = 6,
  PKT_DASH_STATS = 10,
  PKT_CONTROL_UNITS = 11,
  PKT_ERROR_CODES = 12,
  PKT_FACTORY_MODES = 13,
  PKT_DISPLAY_CONFIG = 16,
  PKT_MODE_CONFIG = 18,
  PKT_ACK = 19,
  PKT_CHARGE_CONFIG = 21,
  PKT_LIVE_DATA = 22,
  PKT_RANGE_ESTIMATION = 23,
  PKT_FEATURE_CONFIG = 32,
};

class ZeroBLE;

class PacketTrigger : public Trigger<uint16_t, std::vector<uint8_t>> {
 public:
  explicit PacketTrigger(ZeroBLE *parent);
};

class ZeroBLE : public Component, public ble_client::BLEClientNode, public espbt::ESPBTDeviceListener {
  // --- main values
  SUB_SENSOR(state_of_charge)
  SUB_SENSOR(charge_power)
  SUB_SENSOR(charge_time_remaining)
  SUB_SENSOR(odometer)
  SUB_SENSOR(speed)
  SUB_SENSOR(lean_angle)
  SUB_SENSOR(charge_target)
  SUB_SENSOR(range)
  // --- raw / unverified live data values (scale unknown)
  SUB_SENSOR(energy_consumed_raw)
  SUB_SENSOR(consumption_raw)
  SUB_SENSOR(battery_power)
  SUB_SENSOR(torque_raw)
  SUB_SENSOR(regen_raw)
  SUB_SENSOR(regen_brake_raw)
  SUB_SENSOR(latitude)
  SUB_SENSOR(longitude)
  // --- diagnostics
  SUB_SENSOR(rssi)
  SUB_SENSOR(frames_ok)
  SUB_SENSOR(crc_errors)
  SUB_SENSOR(resyncs)
  SUB_SENSOR(remote_credits)
  SUB_SENSOR(local_credits)
  SUB_SENSOR(last_packet_age)
  SUB_SENSOR(connection_count)
  SUB_SENSOR(bond_count)

  SUB_BINARY_SENSOR(connected)
  SUB_BINARY_SENSOR(charging)
  SUB_BINARY_SENSOR(plugged_in)
  SUB_BINARY_SENSOR(ready)
  SUB_BINARY_SENSOR(passkey_pending)
  SUB_BINARY_SENSOR(bonded)

  SUB_TEXT_SENSOR(link_state)
  SUB_TEXT_SENSOR(last_event)
  SUB_TEXT_SENSOR(vin)
  SUB_TEXT_SENSOR(model)
  SUB_TEXT_SENSOR(protocol_version)
  SUB_TEXT_SENSOR(bike_address)
  SUB_TEXT_SENSOR(last_packet)
  SUB_TEXT_SENSOR(packet_stats)
  SUB_TEXT_SENSOR(charge_config)

 public:
  // ---- Component
  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::AFTER_BLUETOOTH; }

  // ---- BLEClientNode
  void gattc_event_handler(esp_gattc_cb_event_t event, esp_gatt_if_t gattc_if,
                           esp_ble_gattc_cb_param_t *param) override;
  void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) override;

  // ---- ESPBTDeviceListener (advertisement scan, used for learning the bike address and RSSI)
  bool parse_device(const espbt::ESPBTDevice &device) override;

  // ---- configuration (from codegen)
  void set_poll_interval(uint32_t ms) { this->poll_interval_ms_ = ms; }
  void set_request_timeout(uint32_t ms) { this->request_timeout_ms_ = ms; }
  void set_initial_credits(uint8_t c) { this->initial_credits_ = c; }
  void set_chunk_delay(uint32_t ms) { this->chunk_delay_ms_ = ms; }
  void set_security_timeout(uint32_t ms) { this->security_timeout_ms_ = ms; }
  void set_setup_step_timeout(uint32_t ms) { this->step_timeout_ms_ = ms; }
  void set_security_action(uint8_t a) { this->security_action_ = a; }
  void set_name_prefix(const std::string &p) { this->name_prefix_ = p; }
  void set_fixed_address(uint64_t addr) { this->fixed_address_ = addr; }
  void set_learn_timeout(uint32_t ms) { this->learn_timeout_ms_ = ms; }
  void set_mask_sensitive(bool m) { this->mask_sensitive_ = m; }
  void set_idle_release(uint32_t ms) { this->idle_release_ms_ = ms; }
  void set_reconnect_holdoff(uint32_t ms) { this->reconnect_holdoff_ms_ = ms; }
  void set_gatt_dump(bool d) { this->gatt_dump_ = d; }
  void set_restore_values(bool r) { this->restore_values_ = r; }
  void set_write_mtu_char(bool w) { this->write_mtu_char_ = w; }
  void add_packet_trigger(PacketTrigger *t) { this->packet_triggers_.push_back(t); }

  // ---- runtime controls (called from YAML lambdas: switches, buttons, text input)
  void set_enabled(bool enabled);
  bool is_enabled() const { return this->enabled_; }
  void set_learn_mode(bool on);
  bool is_learn_mode() const { return this->learn_mode_; }
  void set_hex_dump(bool on) { this->hex_dump_ = on; }
  bool is_hex_dump() const { return this->hex_dump_; }
  void set_extended_polling(bool on) { this->extended_polling_ = on; }
  bool is_extended_polling() const { return this->extended_polling_; }
  // range estimate settings (same as the Zero app; index order = proto::RangeRoute etc.)
  void set_range_route(uint8_t i);
  void set_range_ride_style(uint8_t i);
  void set_range_temperature(uint8_t i);
  void set_range_terrain(uint8_t i);
  float get_range_km() const { return this->range_km_; }
  void submit_passkey(const std::string &code);
  void confirm_numeric_comparison(bool accept);
  bool request_packet(uint16_t type);  ///< manual read request (allow-list only)
  void probe_all();                    ///< request every allow-listed read type once
  void remove_bond();
  void forget_bike();
  void reconnect();
  void publish_debug_summary();

  // ---- state for YAML (LED etc.)
  LinkState get_link_state() const { return this->link_state_; }
  const char *get_link_state_str() const;
  bool is_ready() const { return this->link_state_ == LinkState::READY; }
  bool is_charging() const { return this->charging_; }
  bool is_plugged_in() const { return this->plugged_in_; }
  float get_soc() const { return this->soc_; }
  bool has_data() const { return this->status_received_; }

  static bool is_allowed_read(uint16_t type);

 protected:
  // GATT operation queue: everything that touches the radio is serialised here.
  enum class OpKind : uint8_t { REGISTER_NOTIFY, WRITE_RSP, WRITE_NO_RSP };
  struct GattOp {
    OpKind kind;
    uint16_t handle;
    std::vector<uint8_t> data;
    const char *label;
  };

  void set_link_state_(LinkState s);
  void event_(const char *fmt, ...) __attribute__((format(printf, 2, 3)));
  void reset_session_();
  void on_connected_();
  void on_services_discovered_();
  void start_security_();
  void on_security_done_(bool ok, int reason);
  void start_tio_setup_();
  void tio_setup_next_();
  void on_tio_ready_();
  void queue_op_(OpKind kind, uint16_t handle, std::vector<uint8_t> data, const char *label, bool front = false);
  void pump_ops_();
  void op_done_(const char *what, int status);
  void pump_tx_();
  void send_request_(uint16_t type);
  void poll_tick_();
  void grant_credits_if_needed_();
  void on_rx_data_(const uint8_t *data, uint16_t len);
  void on_parse_issue_(proto::ParseIssue issue, const uint8_t *data, size_t len, uint32_t a, uint32_t b);
  void handle_packet_(uint16_t type, uint16_t counter, const uint8_t *payload, size_t len);
  void handle_status_(const uint8_t *p, size_t len);
  void handle_live_data_(const uint8_t *p, size_t len);
  void handle_protocol_version_(const uint8_t *p, size_t len);
  void handle_charge_config_(const uint8_t *p, size_t len);
  void handle_range_estimation_(const uint8_t *p, size_t len);
  void update_soc_(float soc);
  void publish_range_();
  void dump_gatt_();
  void log_hex_(const char *prefix, const uint8_t *data, size_t len, bool mask_status);
  void set_bike_address_(uint64_t addr, bool persist);
  void check_bond_identity_();
  void block_for_(uint32_t ms, const char *why);
  void count_packet_type_(uint16_t type);
  static const char *smp_reason_str_(int reason);
  static const char *packet_name_(uint16_t type);

  // ---- config
  uint32_t poll_interval_ms_{5000};
  uint32_t request_timeout_ms_{4000};
  uint8_t initial_credits_{32};
  uint32_t chunk_delay_ms_{30};
  uint32_t security_timeout_ms_{45000};
  uint32_t step_timeout_ms_{6000};
  uint8_t security_action_{ESP_BLE_SEC_ENCRYPT_MITM};
  std::string name_prefix_{"Zero"};
  uint64_t fixed_address_{0};
  uint32_t learn_timeout_ms_{300000};
  bool mask_sensitive_{true};
  uint32_t idle_release_ms_{0};
  uint32_t reconnect_holdoff_ms_{600000};
  bool gatt_dump_{true};
  bool restore_values_{true};
  bool write_mtu_char_{false};
  std::vector<PacketTrigger *> packet_triggers_;

  // ---- runtime flags
  bool enabled_{true};
  bool learn_mode_{false};
  uint32_t learn_started_ms_{0};
  bool hex_dump_{false};
  bool extended_polling_{false};
  LinkState link_state_{LinkState::NO_BIKE};
  uint64_t bike_address_{0};
  ESPPreferenceObject address_pref_;

  /// Last known values, kept in flash so HA shows them again after an ESP restart
  /// (the native API has no retained states like MQTT).
  struct PersistedValues {
    uint32_t magic;
    float soc;
    float odometer_km;
    float charge_target;
    char vin[20];
    char model[40];
  };
  static constexpr uint32_t PERSIST_MAGIC = 0x5A45524F;  // "ZERO"
  ESPPreferenceObject values_pref_;
  PersistedValues persisted_{};
  bool persist_dirty_{false};
  uint32_t last_persist_ms_{0};
  void restore_values_from_flash_();
  void mark_persist_();
  void persist_tick_();
  uint32_t holdoff_until_ms_{0};
  uint8_t security_failures_{0};

  // ---- per-connection state
  uint16_t h_data_tx_{0};     // 0x01 phone -> bike (write without response)
  uint16_t h_data_rx_{0};     // 0x02 bike -> phone (notify)
  uint16_t h_credits_rx_{0};  // 0x03 phone grants credits to bike (write)
  uint16_t h_credits_tx_{0};  // 0x04 bike grants credits to phone (indicate)
  uint16_t h_mtu_rx_{0};      // 0x09 phone's packet size (write)
  uint16_t h_mtu_tx_{0};      // 0x0A bike's packet size (indicate)
  uint16_t att_mtu_{23};
  uint16_t tx_chunk_{20};
  bool encrypted_{false};
  uint8_t setup_step_{0};
  uint32_t step_started_ms_{0};
  bool security_pending_{false};
  uint32_t security_started_ms_{0};
  bool nc_pending_{false};
  std::string pre_passkey_;
  uint32_t pre_passkey_ms_{0};
  uint32_t passkey_requested_ms_{0};
  bool first_gatt_dump_done_{false};

  std::vector<GattOp> ops_;
  bool op_in_flight_{false};
  uint32_t op_started_ms_{0};
  uint32_t next_op_allowed_ms_{0};
  std::vector<uint8_t> tx_buf_;
  uint32_t remote_credits_{0};
  int32_t local_credits_{0};

  proto::FrameParser parser_;
  uint32_t rx_last_ms_{0};

  // request/response tracking
  uint16_t inflight_type_{0};
  uint32_t inflight_since_ms_{0};
  uint16_t last_request_type_{0};
  uint8_t poll_index_{0};
  // bit n set: the bike answered type n only with RESEND (not implemented) -> not polled until reconnect
  uint32_t declined_types_{0};
  bool is_declined_(uint16_t t) const { return t < 32 && (this->declined_types_ >> t) & 1u; }
  uint32_t last_poll_ms_{0};
  std::vector<uint16_t> manual_queue_;
  uint32_t last_rssi_read_ms_{0};
  uint32_t connected_since_ms_{0};
  uint32_t not_charging_since_ms_{0};

  // ---- statistics / values
  uint32_t frames_ok_{0};
  uint32_t crc_errors_{0};
  uint32_t resyncs_{0};
  uint32_t connections_{0};
  uint32_t last_packet_ms_{0};
  uint32_t last_adv_log_ms_{0};
  uint32_t last_adv_rssi_publish_ms_{0};
  std::array<uint16_t, 16> stat_types_{};
  std::array<uint32_t, 16> stat_counts_{};
  bool charging_{false};
  bool plugged_in_{false};
  bool status_received_{false};
  float soc_{NAN};
  float range_km_{NAN};
  proto::RangeFactors range_factors_{proto::DEFAULT_RANGE_FACTORS};
  bool range_factors_from_bike_{false};
  proto::RangeRoute range_route_{proto::RangeRoute::CITY_HIGHWAY};
  proto::RideStyle range_style_{proto::RideStyle::CONSERVATIVE};
  proto::RangeTemp range_temp_{proto::RangeTemp::MILD};
  proto::Terrain range_terrain_{proto::Terrain::FLAT};
  std::string last_vin_;
  std::string last_model_;
};

}  // namespace esphome::zero_ble

#endif  // USE_ESP32
