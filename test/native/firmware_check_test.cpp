// Run: test/native/run.sh GOOD.bin... -- OTHER_MODEL.bin...
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "update/FirmwareCheck.h"

using R = FirmwareCheck::Result;
using Bytes = std::vector<uint8_t>;
static int failed = 0, count = 0;

static R check(const Bytes& d, size_t chunk) {
    FirmwareCheck c;
    for (size_t i = 0; i < d.size(); i += chunk) c.feed(d.data() + i, std::min(chunk, d.size() - i));
    return c.result();
}
static void expect(const std::string& what, R got, R want) {
    count++;
    if (got != want) { failed++; printf("FAIL %s: %s, expected %s\n", what.c_str(), FirmwareCheck::text(got), FirmwareCheck::text(want)); }
}
int main(int argc, char** argv) {
    bool good = true;
    for (int i = 1; i < argc; i++) {
        std::string name = argv[i];
        if (name == "--") { good = false; continue; }
        std::ifstream f(name, std::ios::binary);
        Bytes d((std::istreambuf_iterator<char>(f)), {});
        if (d.empty()) { printf("FAIL cannot read %s\n", name.c_str()); return 1; }
        if (!good) { expect(name, check(d, 2048), R::WRONG_MODEL); continue; }
        for (size_t chunk : {1, 7, 1460, 2048}) expect(name, check(d, chunk), R::OK);
        for (int k = 0; k < 40; k++) {  // one flipped bit anywhere after the header
            Bytes x = d; size_t at = 0x1018 + (size_t)k * 7919 * 13 % (d.size() - 0x1018); x[at] ^= 1 << (k & 7);
            expect("flipped bit", check(x, 2048), R::DAMAGED);
        }
        for (size_t cut : {size_t(1), size_t(4096), d.size() / 2, d.size() - 0x1005}) { Bytes x(d.begin(), d.end() - cut); expect("cut short", check(x, 2048), R::INCOMPLETE); }
        Bytes more = d; more.push_back(0xFF); expect("extra byte", check(more, 2048), R::TOO_LONG);
        Bytes dump = d; dump.resize(0x400000, 0xFF); expect("full dump", check(dump, 2048), R::TOO_LONG);
        Bytes swap = d; std::swap_ranges(swap.begin() + 0x10000, swap.begin() + 0x11000, swap.begin() + 0x20000); expect("swapped blocks", check(swap, 2048), R::DAMAGED);
    }
    expect("empty", check({}, 1), R::EMPTY);
    const char* html = "<!DOCTYPE html><html>"; expect("web page", check(Bytes(html, html + strlen(html)), 5), R::NOT_FIRMWARE);
    expect("gzip", check({0x1F, 0x8B, 8, 0}, 4), R::NOT_FIRMWARE);
    Bytes erased(500000, 0xFF); erased[0] = 0xE9; expect("erased memory", check(erased, 2048), R::NOT_FIRMWARE);
    printf("%s: %d checks\n", failed ? "FAILED" : "all passed", count);
    return failed != 0;
}
