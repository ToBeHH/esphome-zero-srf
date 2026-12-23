// Host unit test for zero_protocol.h:  g++ -std=c++17 -I../components/zero_ble test_protocol.cpp -o t && ./t
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
#include "zero_protocol.h"

using namespace esphome::zero_ble::proto;

static int failures = 0;
#define CHECK(c)                                                   \
  do {                                                             \
    if (!(c)) {                                                    \
      printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c);          \
      failures++;                                                  \
    }                                                              \
  } while (0)

static std::vector<uint8_t> hex(const char *s) {
  std::vector<uint8_t> v;
  while (*s) {
    while (*s == ' ')
      s++;
    if (!*s)
      break;
    unsigned b;
    sscanf(s, "%2x", &b);
    v.push_back((uint8_t) b);
    s += 2;
  }
  return v;
}

struct Collector {
  std::vector<uint16_t> types;
  std::vector<std::vector<uint8_t>> payloads;
  int resync = 0, crc = 0, badlen = 0, noend = 0;
  FrameParser p;
  Collector() {
    p.set_callbacks(
        [this](uint16_t t, uint16_t, const uint8_t *d, size_t n) {
          types.push_back(t);
          payloads.emplace_back(d, d + n);
        },
        [this](ParseIssue i, const uint8_t *, size_t, uint32_t, uint32_t) {
          if (i == ParseIssue::RESYNC) resync++;
          if (i == ParseIssue::CRC_ERROR) crc++;
          if (i == ParseIssue::BAD_LENGTH) badlen++;
          if (i == ParseIssue::MISSING_END) noend++;
        });
  }
  void feed_chunked(const std::vector<uint8_t> &d, size_t chunk) {
    for (size_t i = 0; i < d.size(); i += chunk)
      p.feed(d.data() + i, std::min(chunk, d.size() - i));
  }
};

static std::vector<uint8_t> make_status_payload() {
  std::vector<uint8_t> p(72, 0);
  const char *vin = "538SD3Z4XRCA12345";
  memcpy(p.data(), vin, strlen(vin));
  memcpy(p.data() + 18, "Zero Motorcycles", 16);
  memcpy(p.data() + 35, "SR/F", 4);
  p[51] = 0x01;
  p[52] = 0x0A;
  p[53] = 1;     // charger connected
  p[54] = 1;     // charging
  p[55] = 67;    // SoC
  p[57] = 0;     // not ready
  for (int i = 58; i <= 65; i++) p[i] = 0xAA;  // "passcode"
  p[66] = 33;    // 33 * 100 W = 3300 W
  p[67] = 0;
  p[68] = 95;    // 95 min
  p[69] = 0;
  return p;
}

int main() {
  // 1. CRC check value
  const char *nine = "123456789";
  CHECK(crc32((const uint8_t *) nine, 9) == 0xCBF43926u);

  // 2. ZeroLogs example: protocol version request
  auto f1 = build_frame(1, nullptr, 0);
  CHECK(f1 == hex("f1f2f4f8 00000000 0100 0000 bd9067f9 f8f4f2f1"));
  CHECK(f1.size() == 20);

  // 3. status frame, chunked in 20-byte notifications with leading garbage
  auto sp = make_status_payload();
  auto fs = build_frame(3, sp.data(), sp.size());
  CHECK(fs.size() == 20 + 72);
  {
    Collector c;
    std::vector<uint8_t> stream = {0x00, 0x11, 0x22};
    stream.insert(stream.end(), fs.begin(), fs.end());
    c.feed_chunked(stream, 20);
    CHECK(c.types.size() == 1);
    CHECK(c.resync == 1);
    if (!c.payloads.empty()) {
      Status s;
      CHECK(decode_status(c.payloads[0].data(), c.payloads[0].size(), s));
      CHECK(s.vin == "538SD3Z4XRCA12345");
      CHECK(s.manufacturer == "Zero Motorcycles");
      CHECK(s.model == "SR/F");
      CHECK(s.charger_connected && s.charging && !s.ready);
      CHECK(s.soc == 67);
      CHECK(s.charge_power_w == 3300.0f);
      CHECK(s.charge_minutes == 95);
    }
  }

  // 4. corrupted frame followed by a good one -> 1 CRC error, good frame decoded
  {
    Collector c;
    auto bad = fs;
    bad[30] ^= 0xFF;
    std::vector<uint8_t> stream = bad;
    stream.insert(stream.end(), f1.begin(), f1.end());
    c.feed_chunked(stream, 7);
    CHECK(c.crc == 1);
    CHECK(c.types.size() == 1 && c.types[0] == 1);
  }

  // 5. start marker split across notifications + two frames in one chunk
  {
    Collector c;
    std::vector<uint8_t> stream = f1;
    stream.insert(stream.end(), fs.begin(), fs.end());
    stream.insert(stream.end(), f1.begin(), f1.end());
    c.feed_chunked(stream, 3);
    CHECK(c.types.size() == 3);
    CHECK(c.resync == 0 && c.crc == 0);
    Collector d;
    d.feed_chunked(stream, 200);
    CHECK(d.types.size() == 3);
  }

  // 6. live data
  {
    std::vector<uint8_t> lp(40, 0);
    auto put32 = [&](int o, int32_t v) { for (int i = 0; i < 4; i++) lp[o + i] = (v >> (8 * i)) & 0xFF; };
    auto put16 = [&](int o, int16_t v) { lp[o] = v & 0xFF; lp[o + 1] = (v >> 8) & 0xFF; };
    put32(0, 123456);     // 12345.6 km
    put16(10, 5123);      // 51.23 km/h
    put32(12, -153);      // -15.3 deg
    put32(30, 17481500);  // 10.016 deg lon (rad*1e8)
    put32(34, 93450000);  // 53.543 deg lat
    lp[38] = 66;
    auto fl = build_frame(22, lp.data(), lp.size());
    Collector c;
    c.feed_chunked(fl, 20);
    CHECK(c.types.size() == 1 && c.types[0] == 22);
    Live l;
    CHECK(decode_live(c.payloads[0].data(), c.payloads[0].size(), l));
    CHECK(l.odometer_km() > 12345.5f && l.odometer_km() < 12345.7f);
    CHECK(l.speed_kmh() > 51.22f && l.speed_kmh() < 51.24f);
    CHECK(l.lean_deg() < -15.29f && l.lean_deg() > -15.31f);
    CHECK(l.lat_deg() > 53.54 && l.lat_deg() < 53.55);
    CHECK(l.lon_deg() > 10.01 && l.lon_deg() < 10.02);
    CHECK(l.soc == 66);
  }

  // 7. absurd block count must not stall the parser
  {
    Collector c;
    std::vector<uint8_t> junk = hex("f1f2f4f8 ffffff7f 0300 0000");
    junk.insert(junk.end(), f1.begin(), f1.end());
    c.feed_chunked(junk, 20);
    CHECK(c.badlen == 1);
    CHECK(c.types.size() == 1);
  }

  // 8. odd payload length padded to 4-byte blocks
  {
    uint8_t six[6] = {1, 0, 80, 0, 0, 0};
    auto f = build_frame(21, six, 6);
    CHECK(f.size() == 20 + 8);
    Collector c;
    c.feed_chunked(f, 20);
    ChargeConfig cc;
    CHECK(c.types.size() == 1 && decode_charge_config(c.payloads[0].data(), c.payloads[0].size(), cc));
    CHECK(cc.active && cc.target == 80);
  }

  // 9. RangeEstimation (type 23): fixed factors from issue #2, range computed like the app
  {
    auto rp = hex("B3 6D 87 5A 78 64 5A 50 64 5A 5A 5F 64 64 5A");
    auto f = build_frame(23, rp.data(), rp.size());
    Collector c;
    c.feed_chunked(f, 20);
    RangeFactors rf{};
    CHECK(c.types.size() == 1 && c.types[0] == 23);
    CHECK(decode_range_factors(c.payloads[0].data(), c.payloads[0].size(), rf));
    CHECK(range_factors_equal(rf, DEFAULT_RANGE_FACTORS));
    CHECK(rf.route[0] == 179 && rf.route[4] == 120 && rf.capacity[0] == 100 && rf.terrain[1] == 90);
    // 100 % city, best case: 179 mi
    double r = estimate_range_miles(100, rf, RangeRoute::CITY, RideStyle::CONSERVATIVE, RangeTemp::WARM, Terrain::FLAT);
    CHECK(r > 178.99 && r < 179.01);
    // 50 % freeway, aggressive, cold, hill: 0.5 * 90 * 0.9 * 0.9 * 0.9 = 32.805 mi
    r = estimate_range_miles(50, rf, RangeRoute::FREEWAY, RideStyle::AGGRESSIVE, RangeTemp::COLD, Terrain::HILL);
    CHECK(r > 32.80 && r < 32.81);
    CHECK(std::isnan(estimate_range_miles(NAN, rf, RangeRoute::CITY, RideStyle::CONSERVATIVE, RangeTemp::WARM,
                                          Terrain::FLAT)));
    // like the app: capped at 100 %, miles rounded, km truncated
    r = estimate_range_miles(110, rf, RangeRoute::CITY, RideStyle::CONSERVATIVE, RangeTemp::WARM, Terrain::FLAT);
    CHECK(r > 178.99 && r < 179.01);
    r = estimate_range_miles(67, rf, RangeRoute::CITY_HIGHWAY, RideStyle::CONSERVATIVE, RangeTemp::MILD, Terrain::FLAT);
    CHECK(app_range_km(r) == 138);  // 85.93 mi -> 86 mi -> 138.40 km
    // too short or a zero factor -> rejected
    CHECK(!decode_range_factors(rp.data(), 14, rf));
    rp[3] = 0;
    CHECK(!decode_range_factors(rp.data(), rp.size(), rf));
  }

  printf("%s (%d failures)\n", failures ? "FAILED" : "ALL TESTS PASSED", failures);
  return failures ? 1 : 0;
}
