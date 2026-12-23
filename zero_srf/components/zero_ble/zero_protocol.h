#pragma once

// Zero Motorcycles Gen3 BLE protocol - framing and decoders.
// Header-only and free of ESPHome dependencies so it can be unit-tested on the host
// (see zero_srf/test/test_protocol.cpp).
//
// Frame (all little-endian):
//   F1 F2 F4 F8 | u32 blocks | u16 type | u16 counter | payload (blocks*4, zero padded) | u32 CRC | F8 F4 F2 F1
//   CRC-32 (zlib/IEEE: reflected 0xEDB88320, init/xorout 0xFFFFFFFF) over start marker .. end of payload.
//   Verified against the ZeroLogs example: f1f2f4f8 00000000 0100 0000 bd9067f9 f8f4f2f1 (protocol version request)

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace esphome::zero_ble::proto {

static constexpr uint8_t MAGIC_START[4] = {0xF1, 0xF2, 0xF4, 0xF8};
static constexpr uint8_t MAGIC_END[4] = {0xF8, 0xF4, 0xF2, 0xF1};
static constexpr size_t FRAME_OVERHEAD = 20;  // start(4) blocks(4) type(2) counter(2) crc(4) end(4)
static constexpr uint32_t MAX_BLOCKS = 512;   // 2 KiB payload; anything larger is treated as garbage
static constexpr size_t MAX_BUFFER = 4096;

inline uint16_t le16(const uint8_t *p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }
inline uint32_t le32(const uint8_t *p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline int16_t les16(const uint8_t *p) { return static_cast<int16_t>(le16(p)); }
inline int32_t les32(const uint8_t *p) { return static_cast<int32_t>(le32(p)); }

inline uint32_t crc32(const uint8_t *data, size_t len) {
  uint32_t crc = 0xFFFFFFFFu;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (int b = 0; b < 8; b++)
      crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
  }
  return ~crc;
}

inline std::vector<uint8_t> build_frame(uint16_t type, const uint8_t *payload, size_t len, uint16_t counter = 0) {
  const uint32_t blocks = static_cast<uint32_t>((len + 3) / 4);
  std::vector<uint8_t> f;
  f.reserve(FRAME_OVERHEAD + blocks * 4);
  f.insert(f.end(), MAGIC_START, MAGIC_START + 4);
  for (int i = 0; i < 4; i++)
    f.push_back(static_cast<uint8_t>((blocks >> (8 * i)) & 0xFF));
  f.push_back(static_cast<uint8_t>(type & 0xFF));
  f.push_back(static_cast<uint8_t>(type >> 8));
  f.push_back(static_cast<uint8_t>(counter & 0xFF));
  f.push_back(static_cast<uint8_t>(counter >> 8));
  if (len > 0 && payload != nullptr)
    f.insert(f.end(), payload, payload + len);
  for (size_t i = len; i < blocks * 4; i++)
    f.push_back(0);
  const uint32_t crc = crc32(f.data(), f.size());
  for (int i = 0; i < 4; i++)
    f.push_back(static_cast<uint8_t>((crc >> (8 * i)) & 0xFF));
  f.insert(f.end(), MAGIC_END, MAGIC_END + 4);
  return f;
}

enum class ParseIssue : uint8_t {
  RESYNC,        ///< bytes dropped before a start marker (data = dropped bytes)
  BAD_LENGTH,    ///< implausible block count (data = header)
  CRC_ERROR,     ///< CRC mismatch (data = whole frame)
  MISSING_END,   ///< CRC ok but end marker missing (frame accepted)
  OVERFLOW_DROP  ///< buffer overflow, buffer cleared
};

/// Stream reassembler: feed notification chunks, get CRC-checked frames.
class FrameParser {
 public:
  using FrameCb = std::function<void(uint16_t type, uint16_t counter, const uint8_t *payload, size_t len)>;
  using IssueCb = std::function<void(ParseIssue issue, const uint8_t *data, size_t len, uint32_t a, uint32_t b)>;

  void set_callbacks(FrameCb on_frame, IssueCb on_issue) {
    this->on_frame_ = std::move(on_frame);
    this->on_issue_ = std::move(on_issue);
  }
  void clear() { this->buf_.clear(); }
  size_t buffered() const { return this->buf_.size(); }
  const std::vector<uint8_t> &buffer() const { return this->buf_; }

  void feed(const uint8_t *data, size_t len) {
    if (this->buf_.size() + len > MAX_BUFFER) {
      this->issue_(ParseIssue::OVERFLOW_DROP, this->buf_.data(), this->buf_.size(), 0, 0);
      this->buf_.clear();
    }
    this->buf_.insert(this->buf_.end(), data, data + len);
    this->process_();
  }

 protected:
  void issue_(ParseIssue i, const uint8_t *d, size_t n, uint32_t a, uint32_t b) {
    if (this->on_issue_)
      this->on_issue_(i, d, n, a, b);
  }

  void process_() {
    auto &b = this->buf_;
    while (b.size() >= 4) {
      if (memcmp(b.data(), MAGIC_START, 4) != 0) {
        size_t pos = 1;
        while (pos + 4 <= b.size() && memcmp(b.data() + pos, MAGIC_START, 4) != 0)
          pos++;
        if (pos + 4 > b.size()) {
          // no complete marker: keep the last 3 bytes, they may be the start of one
          pos = b.size() - 3;
        }
        if (pos == 0)
          return;
        this->issue_(ParseIssue::RESYNC, b.data(), pos, 0, 0);
        b.erase(b.begin(), b.begin() + pos);
        continue;
      }
      if (b.size() < 12)
        return;
      const uint32_t blocks = le32(b.data() + 4);
      if (blocks > MAX_BLOCKS) {
        this->issue_(ParseIssue::BAD_LENGTH, b.data(), 12, blocks, 0);
        b.erase(b.begin());
        continue;
      }
      const size_t total = FRAME_OVERHEAD + blocks * 4;
      if (b.size() < total)
        return;
      const size_t crc_pos = 12 + blocks * 4;
      const uint32_t calc = crc32(b.data(), crc_pos);
      const uint32_t rx = le32(b.data() + crc_pos);
      const bool end_ok = memcmp(b.data() + crc_pos + 4, MAGIC_END, 4) == 0;
      if (calc != rx) {
        this->issue_(ParseIssue::CRC_ERROR, b.data(), total, calc, rx);
        b.erase(b.begin());
        continue;
      }
      if (!end_ok)
        this->issue_(ParseIssue::MISSING_END, b.data(), total, 0, 0);
      const uint16_t type = le16(b.data() + 8);
      const uint16_t counter = le16(b.data() + 10);
      std::vector<uint8_t> payload(b.begin() + 12, b.begin() + crc_pos);
      b.erase(b.begin(), b.begin() + total);
      if (this->on_frame_)
        this->on_frame_(type, counter, payload.data(), payload.size());
    }
  }

  std::vector<uint8_t> buf_;
  FrameCb on_frame_;
  IssueCb on_issue_;
};

inline std::string fixed_string(const uint8_t *p, size_t max_len) {
  size_t n = 0;
  while (n < max_len && p[n] != 0)
    n++;
  std::string s;
  s.reserve(n);
  for (size_t i = 0; i < n; i++) {
    const char c = static_cast<char>(p[i]);
    s.push_back((c >= 0x20 && c < 0x7F) ? c : '?');
  }
  return s;
}

// ---- Status (type 3), layout from ZeroBLE StatusPacket -------------------------------------
static constexpr size_t STATUS_MIN_LEN = 70;
static constexpr size_t STATUS_MASK_FROM = 58;  // 58..65: passcode-like field, never publish
static constexpr size_t STATUS_MASK_TO = 65;

struct Status {
  std::string vin;           // 0..17
  std::string manufacturer;  // 18..34
  std::string model;         // 35..50
  uint8_t b51{0}, b52{0}, b56{0};
  bool charger_connected{false};  // 53
  bool charging{false};           // 54
  uint8_t soc{0};                 // 55 (%)
  bool ready{false};              // 57
  float charge_power_w{0};        // 66..67 s16 * 100 W
  uint16_t charge_minutes{0};     // 68..69
};

inline bool decode_status(const uint8_t *p, size_t len, Status &s) {
  if (len < STATUS_MIN_LEN)
    return false;
  s.vin = fixed_string(p + 0, 18);
  s.manufacturer = fixed_string(p + 18, 17);
  s.model = fixed_string(p + 35, 16);
  s.b51 = p[51];
  s.b52 = p[52];
  s.b56 = p[56];
  s.charger_connected = p[53] != 0;
  s.charging = p[54] != 0;
  s.soc = p[55];
  s.ready = p[57] != 0;
  s.charge_power_w = static_cast<float>(les16(p + 66)) * 100.0f;
  s.charge_minutes = le16(p + 68);
  return true;
}

// ---- LiveData (type 22), layout from ZeroBLE LiveDataPacket ---------------------------------
static constexpr size_t LIVE_MIN_LEN = 39;

struct Live {
  uint32_t odo_raw{0};     // * 100 m
  int32_t consumed{0};     // unknown scale
  int16_t consumption{0};  // unknown scale
  int16_t speed_raw{0};    // km/h * 100
  int32_t angle_raw{0};    // deg * 10 (left negative)
  int16_t power{0};        // unknown scale
  int32_t torque{0};
  int32_t regen{0};
  int32_t regen_brake{0};
  int32_t lon_raw{0};  // rad * 1e8
  int32_t lat_raw{0};
  uint8_t soc{0};
  float odometer_km() const { return odo_raw / 10.0f; }
  float speed_kmh() const { return speed_raw / 100.0f; }
  float lean_deg() const { return angle_raw / 10.0f; }
  double lat_deg() const { return lat_raw * 57.29577951308e-8; }
  double lon_deg() const { return lon_raw * 57.29577951308e-8; }
};

inline bool decode_live(const uint8_t *p, size_t len, Live &l) {
  if (len < LIVE_MIN_LEN)
    return false;
  l.odo_raw = le32(p + 0);
  l.consumed = les32(p + 4);
  l.consumption = les16(p + 8);
  l.speed_raw = les16(p + 10);
  l.angle_raw = les32(p + 12);
  l.power = les16(p + 16);
  l.torque = les32(p + 18);
  l.regen = les32(p + 22);
  l.regen_brake = les32(p + 26);
  l.lon_raw = les32(p + 30);
  l.lat_raw = les32(p + 34);
  l.soc = p[38];
  return true;
}

// ---- ChargeConfig (type 21), layout from ZeroBLE ChargeConfigPacket -------------------------
// (ZeroBLE uses type 27, which is the Starcom registration; the Zero app reads the charge target with 21)
struct ChargeConfig {
  bool active{false}, storage_mode{false}, over_charge{false}, recurring{false}, override_{false};
  uint8_t target{0};
};

inline bool decode_charge_config(const uint8_t *p, size_t len, ChargeConfig &c) {
  if (len < 6)
    return false;
  c.active = p[0] != 0;
  c.storage_mode = p[1] != 0;
  c.target = p[2];
  c.over_charge = p[3] != 0;
  c.recurring = p[4] != 0;
  c.override_ = p[5] != 0;
  return true;
}

// ---- RangeEstimation (type 23): fixed range factors, see issue #2 ---------------------------
// Not a range reading: 15 constants built into the MBB firmware. The app computes the range itself:
//   range = SoC/100 * route * cap_new/100 * ride_style/100 * temp/100 * terrain/100
// Route ranges are in miles (they match Zero's published city/highway figures in miles).
// Route type, ride style, temperature and terrain are app settings; only cap_new is used.
static constexpr size_t RANGE_FACTORS_LEN = 15;

enum class RangeRoute : uint8_t { CITY = 0, HIGHWAY, CITY_HIGHWAY, FREEWAY, CITY_FREEWAY };
enum class RideStyle : uint8_t { CONSERVATIVE = 0, AGGRESSIVE };
enum class RangeTemp : uint8_t { COLD = 0, MILD, WARM };
enum class Terrain : uint8_t { FLAT = 0, HILL };

struct RangeFactors {
  uint8_t route[5];       // 0..4  city, highway, city/highway, freeway, city/freeway (miles)
  uint8_t capacity[3];    // 5..7  new / midlife / old (%)
  uint8_t ride_style[2];  // 8..9  conservative / aggressive (%)
  uint8_t temp[3];        // 10..12 cold / mild / warm (%)
  uint8_t terrain[2];     // 13..14 flat / hill (%)
};

/// Values seen in MBB firmware r30 and r46 (B3 6D 87 5A 78 64 5A 50 64 5A 5A 5F 64 64 5A).
static constexpr RangeFactors DEFAULT_RANGE_FACTORS = {
    {179, 109, 135, 90, 120}, {100, 90, 80}, {100, 90}, {90, 95, 100}, {100, 90}};

inline bool range_factors_equal(const RangeFactors &a, const RangeFactors &b) {
  return memcmp(&a, &b, sizeof(RangeFactors)) == 0;
}

inline bool decode_range_factors(const uint8_t *p, size_t len, RangeFactors &f) {
  static_assert(sizeof(RangeFactors) == RANGE_FACTORS_LEN, "RangeFactors must be packed bytes");
  if (len < RANGE_FACTORS_LEN)
    return false;
  // a zero factor would mean range 0 - treat it as a layout mismatch
  for (size_t i = 0; i < RANGE_FACTORS_LEN; i++)
    if (p[i] == 0)
      return false;
  memcpy(&f, p, RANGE_FACTORS_LEN);
  return true;
}

static constexpr double KM_PER_MILE = 1.609344;

/// Estimated range in miles, computed like the Zero app does. Returns NAN for an invalid SoC.
inline double estimate_range_miles(float soc, const RangeFactors &f, RangeRoute route, RideStyle style,
                                   RangeTemp temp, Terrain terrain) {
  if (std::isnan(soc) || soc < 0)
    return NAN;
  if (soc > 100)
    soc = 100;  // the app caps the range at the 100 % value (Extended Range reports up to about 110 %)
  return soc / 100.0 * f.route[static_cast<uint8_t>(route)] * f.capacity[0] / 100.0 *
         f.ride_style[static_cast<uint8_t>(style)] / 100.0 * f.temp[static_cast<uint8_t>(temp)] / 100.0 *
         f.terrain[static_cast<uint8_t>(terrain)] / 100.0;
}

// km as shown by the app: (int)(round(miles) * factor)
inline int app_range_km(double miles) { return static_cast<int>(std::lround(miles) * KM_PER_MILE); }

// ---- ProtocolVersion (type 1) ---------------------------------------------------------------
struct Version {
  uint8_t raw0{0}, major{0}, minor{0}, patch{0};
};

inline bool decode_version(const uint8_t *p, size_t len, Version &v) {
  if (len < 4)
    return false;
  v.raw0 = p[0];
  v.major = p[1];
  v.minor = p[2];
  v.patch = p[3];
  return true;
}

}  // namespace esphome::zero_ble::proto
