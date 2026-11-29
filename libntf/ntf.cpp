/*
 * SPDX-FileCopyrightText: The LineageOS Project
 * SPDX-License-Identifier: Apache-2.0
 */

#define LOG_TAG "libntf"

#include <android-base/logging.h>
#include <android-base/properties.h>

#include <algorithm>
#include <bitset>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>

using android::base::GetProperty;

namespace {

// Upper bound; the real count depends on the firmware
constexpr size_t kMaxFeatures = 256;

using Features = std::bitset<kMaxFeatures>;

// Parses a property such as "0x1fL". Bit n of the number is flag n.
Features ReadFeatures(const std::string& name) {
    std::string prop = "ro.vendor.nothing.feature." + name;
    std::string str = GetProperty(prop, "");

    std::string_view value = str;
    if (value.starts_with("0x")) {
        value.remove_prefix(2);
    }
    if (value.ends_with('L')) {
        value.remove_suffix(1);
    }

    Features features;
    size_t digits = std::min(value.size(), kMaxFeatures / 4);
    for (size_t i = 0; i < digits; i++) {
        unsigned char c = value[value.size() - 1 - i];
        if (!std::isxdigit(c)) {
            LOG(ERROR) << "Invalid value for " << prop;
            return {};
        }

        int digit = std::isdigit(c) ? c - '0' : std::tolower(c) - 'a' + 10;
        for (size_t bit = 0; bit < 4; bit++) {
            features[i * 4 + bit] = (digit >> bit) & 1;
        }
    }

    return features;
}

Features ReadDeviceFeatures() {
    std::string device = GetProperty("ro.product.vendor.device", "");
    std::string product = GetProperty("ro.product.vendor.name", "");

    Features base = ReadFeatures("base");
    Features diff = ReadFeatures("diff.device." + device);
    LOG_IF(WARNING, base.none() || diff.none()) << "No feature properties for " << device;

    Features features = base ^ diff ^ ReadFeatures("diff.product." + product);
    if (GetProperty("ro.boot.pbid", "") == "Pro") {
        features ^= ReadFeatures("diff.plus." + device);
    }

    return features;
}

}  // namespace

// Called by Nothing's vendor blobs
extern "C" bool GetNtFeature(uint32_t feature) {
    static const Features sFeatures = ReadDeviceFeatures();

    return feature < kMaxFeatures && sFeatures[feature];
}
