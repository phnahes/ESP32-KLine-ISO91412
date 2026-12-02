#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "Iso9141.h"
#include "PidCatalog.h"
#include "PidDecoder.h"
#include "PidScheduler.h"

namespace {

void expect(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", message);
        std::exit(1);
    }
}

void testChecksumAndBuild() {
    const uint8_t payload[] = {0x01, 0x0C};
    expect(iso9141::checksum(payload, sizeof(payload)) == 0x0D,
           "checksum of payload 01 0C should be 0D");
    const uint8_t headerAndPayload[] = {0x68, 0x6A, 0xF1, 0x01, 0x0C};
    expect(iso9141::checksum(headerAndPayload, sizeof(headerAndPayload)) == 0xD0,
           "checksum of full RPM request should be D0");

    uint8_t request[16] = {0};
    const uint8_t pid[] = {0x0C};
    const size_t len = iso9141::buildRequest(0x01, pid, sizeof(pid),
                                             request, sizeof(request));
    const uint8_t expected[] = {0x68, 0x6A, 0xF1, 0x01, 0x0C, 0xD0};
    expect(len == sizeof(expected), "RPM request length");
    expect(std::memcmp(request, expected, sizeof(expected)) == 0,
           "RPM request bytes");

    const uint8_t mode03[] = {0x68, 0x6A, 0xF1, 0x03, 0xC6};
    const size_t len03 = iso9141::buildRequest(0x03, nullptr, 0, request,
                                               sizeof(request));
    expect(len03 == sizeof(mode03), "mode 03 length");
    expect(std::memcmp(request, mode03, sizeof(mode03)) == 0, "mode 03 bytes");

    const uint8_t mode04[] = {0x68, 0x6A, 0xF1, 0x04, 0xC7};
    const size_t len04 = iso9141::buildRequest(0x04, nullptr, 0, request,
                                               sizeof(request));
    expect(len04 == sizeof(mode04), "mode 04 length");
    expect(std::memcmp(request, mode04, sizeof(mode04)) == 0, "mode 04 bytes");
}

void testParseResponse() {
    const uint8_t frame[] = {0x48, 0x6B, 0x10, 0x41, 0x0C, 0x1A, 0xF8, 0x22};
    uint8_t source = 0;
    uint8_t service = 0;
    const uint8_t* data = nullptr;
    size_t dataLen = 0;
    expect(iso9141::parseResponse(frame, sizeof(frame), source, service,
                                  data, dataLen),
           "valid response should parse");
    expect(source == 0x10, "source should be 0x10");
    expect(service == 0x41, "service should be 0x41");
    expect(dataLen == 3, "data length should be 3");
    expect(data[0] == 0x0C && data[1] == 0x1A && data[2] == 0xF8,
           "PID and RPM bytes");

    uint8_t corrupted[sizeof(frame)];
    std::memcpy(corrupted, frame, sizeof(frame));
    corrupted[sizeof(corrupted) - 1] ^= 0xFF;
    expect(!iso9141::parseResponse(corrupted, sizeof(corrupted), source,
                                   service, data, dataLen),
           "bad checksum should fail");
}

void testFiveBaud() {
    uint8_t bits[10] = {0};
    iso9141::encode5Baud(0x33, bits);
    const uint8_t expected[10] = {0, 1, 1, 0, 0, 1, 1, 0, 0, 1};
    expect(std::memcmp(bits, expected, sizeof(expected)) == 0,
           "0x33 5-baud bit order");
}

void testDtcDecode() {
    char code[6] = {0};
    expect(iso9141::decodeDtc(0x01, 0x33, code), "P0133 should decode");
    expect(std::strcmp(code, "P0133") == 0, "P0133 text");

    expect(iso9141::decodeDtc(0x03, 0x00, code), "P0300 should decode");
    expect(std::strcmp(code, "P0300") == 0, "P0300 text");

    expect(iso9141::decodeDtc(0xC1, 0x00, code), "U0100 should decode");
    expect(std::strcmp(code, "U0100") == 0, "U0100 text");

    expect(!iso9141::decodeDtc(0x00, 0x00, code), "00 00 is padding");
}

void testPidDecode() {
    LiveData live;

    const uint8_t rpm[] = {0x1A, 0xF8};
    expect(pids::decode(0x0C, rpm, sizeof(rpm), live), "RPM PID decode");
    expect(live.rpm > 1725.9f && live.rpm < 1726.1f, "RPM value");
    expect(live.valid, "live should be valid");

    const uint8_t speed[] = {0x64};
    expect(pids::decode(0x0D, speed, sizeof(speed), live), "speed PID decode");
    expect(live.speed == 100.0f, "speed value");

    const uint8_t coolant[] = {0x57};
    expect(pids::decode(0x05, coolant, sizeof(coolant), live), "coolant decode");
    expect(live.coolant == 47.0f, "coolant value");

    const uint8_t status[] = {0x83, 0x00, 0x07, 0x65};
    expect(pids::decode(0x01, status, sizeof(status), live), "PID 01 decode");
    expect(live.mil, "MIL should be on");
    expect(live.dtcCount == 3, "DTC count should be 3");

    const uint8_t shortPayload[] = {0x00};
    expect(!pids::decode(0x0C, shortPayload, sizeof(shortPayload), live),
           "short RPM payload should fail");
}

void testPidCatalog() {
    const uint32_t masks[3] = {
        (1UL << 27) | (1UL << 20) | (1UL << 19) | (1UL << 0),
        0,
        0,
    };  // PID 05, 0C, 0D, 20
    uint8_t pids[16] = {0};
    const size_t count = collectSupportedPids(masks, pids, sizeof(pids));
    expect(count == 4, "supported PID count");
    expect(pids[0] == 0x05 && pids[1] == 0x0C && pids[2] == 0x0D &&
               pids[3] == 0x20,
           "supported PID order");
    expect(std::strcmp(pidName(0x0C), "RPM") == 0, "PID name RPM");
}

void testScheduler() {
    PidScheduler scheduler;
    const uint32_t mask0 = (1UL << 20) | (1UL << 19);  // PID 0C and 0D
    scheduler.begin(mask0, 0, 0);
    expect(scheduler.supported(0x0C), "0x0C should be supported");
    expect(scheduler.supported(0x0D), "0x0D should be supported");
    expect(!scheduler.supported(0x05), "0x05 should not be supported");

    expect(scheduler.nextFast() == 0x0C, "first fast PID");
    expect(scheduler.nextFast() == 0x0D, "second fast PID");
    expect(scheduler.nextSlow() == 0, "no slow PID");
}

}  // namespace

int main() {
    testChecksumAndBuild();
    testParseResponse();
    testFiveBaud();
    testDtcDecode();
    testPidDecode();
    testPidCatalog();
    testScheduler();
    std::printf("OK: protocol tests passed\n");
    return 0;
}
