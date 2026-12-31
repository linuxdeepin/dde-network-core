#include <gtest/gtest.h>

// Replicate the flag definitions from src/netutils.h
#define AP_FLAGS_HE 0x10
#define AP_FLAGS_EHT 0x20

// Mock class replicating the isWlan7()/isWlan6() logic from
// AccessPointsProxyInter (checking flags against AP_FLAGS_EHT/AP_FLAGS_HE)
class MockAccessPoint {
public:
    void setFlags(int flags) { m_flags = flags; }
    bool isWlan7() const { return (m_flags & AP_FLAGS_EHT) != 0; }
    bool isWlan6() const { return (m_flags & AP_FLAGS_HE) != 0; }
private:
    int m_flags = 0;
};

// Test: WiFi7 (802.11be) AP reports both HE (0x10) and EHT (0x20)
TEST(Wlan7Test, WiFi7ReportsBothHEAndEHT) {
    MockAccessPoint ap;
    ap.setFlags(0x30); // HE | EHT
    EXPECT_TRUE(ap.isWlan7());
    EXPECT_TRUE(ap.isWlan6());
}

// Test: WiFi6 (802.11ax) AP reports only HE (0x10), no EHT
TEST(Wlan7Test, WiFi6ReportsOnlyHE) {
    MockAccessPoint ap;
    ap.setFlags(0x10); // HE only
    EXPECT_FALSE(ap.isWlan7());
    EXPECT_TRUE(ap.isWlan6());
}

// Test: WiFi5 (802.11ac) AP reports neither HE nor EHT
TEST(Wlan7Test, WiFi5ReportsNeither) {
    MockAccessPoint ap;
    ap.setFlags(0x00);
    EXPECT_FALSE(ap.isWlan7());
    EXPECT_FALSE(ap.isWlan6());
}

// Test: EHT bit alone (hypothetical, should still be WiFi7)
TEST(Wlan7Test, EHTOnlyIsWlan7) {
    MockAccessPoint ap;
    ap.setFlags(0x20); // EHT only
    EXPECT_TRUE(ap.isWlan7());
    EXPECT_FALSE(ap.isWlan6());
}
