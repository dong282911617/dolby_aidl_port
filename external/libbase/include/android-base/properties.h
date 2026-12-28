#pragma once
#include <string>
#include <cstdint>
namespace android { namespace base {
std::string GetProperty(const std::string& key, const std::string& default_value);
bool GetBoolProperty(const std::string& key, bool default_value);
template <typename T> T GetIntProperty(const std::string& key, T default_value, T min, T max);
int32_t GetIntProperty(const std::string& key, int32_t default_value);
int64_t GetIntProperty(const std::string& key, int64_t default_value);
bool SetProperty(const std::string& key, const std::string& value);
}}  // namespace android::base
