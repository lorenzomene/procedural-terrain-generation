#pragma once

#include <array>
#include <cstdint>

namespace terrain {

using HashTable = std::array<std::uint8_t, 512>;

HashTable createHash(std::uint32_t seed);
double perlin2(double x, double y, const HashTable& hash);
double fbm2(double x, double y, const HashTable& hash, int octaves = 5,
            double lacunarity = 2.0, double persistence = 0.5);

}
