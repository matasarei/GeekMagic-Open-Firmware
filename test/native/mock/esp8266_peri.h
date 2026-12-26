// A pretend SPI port: every start copies the 64 bytes, and the port then stays busy for a random time.
#pragma once
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>
struct FakeSpi {
    uint32_t words[16] = {}, bits = 0; int busy = 0, early = 0; std::vector<uint8_t> sent; std::mt19937 dice{7};
    bool isBusy() { if (busy > 0) { busy--; return true; } return false; }
    void go() { early += busy > 0; const auto* b = reinterpret_cast<uint8_t*>(words); sent.insert(sent.end(), b, b + ((bits >> 17 & 511) + 1) / 8); busy = dice() % 9; }
};
extern FakeSpi spi;
struct FakeCommand { uint32_t operator&(uint32_t) const { return spi.isBusy(); } void operator|=(uint32_t) const { spi.go(); } };
#define SPI1CMD FakeCommand()
#define SPIBUSY (1u << 18)
#define SPI1U1 spi.bits
#define SPI1W0 spi.words[0]
#define SPILMOSI 17
#define SPILMISO 8
#define SPIMMOSI 0x1FFu
#define SPIMMISO 0x1FFu
