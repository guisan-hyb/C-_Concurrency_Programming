#include "RedisConfig.h"

#include <cstdlib>
#include <stdexcept>
#include <string>

static std::string ReadEnvironment(const char* name) {
#ifdef _MSC_VER
    char* rawValue = nullptr;
    std::size_t rawSize = 0;
    if (_dupenv_s(&rawValue, &rawSize, name) != 0 || rawValue == nullptr) {
        std::free(rawValue);
        return "";
    }

    std::string value(rawValue);
    std::free(rawValue);
    return value;
#else
    const char* value = std::getenv(name);
    if (value == nullptr) {
        return "";
    }
    return std::string(value);
#endif
}

static int ReadIntegerEnvironment(const char* name, int defaultValue, int minimum, int maximum) {
    std::string text = ReadEnvironment(name);
    if (text.empty()) {
        return defaultValue;
    }

    try {
        std::size_t used = 0;
        int value = std::stoi(text, &used);
        if (used != text.size() || value < minimum || value > maximum) {
            throw std::invalid_argument("out of range");
        }
        return value;
    }
    catch (const std::exception&) {
        throw std::invalid_argument(std::string("Invalid environment variable ") + name);
    }
}

RedisConfig LoadRedisConfig() {
    RedisConfig config;

    std::string host = ReadEnvironment("DISTLOCK_REDIS_HOST");
    if (!host.empty()) {
        config.host = host;
    }
    std::string user = ReadEnvironment("DISTLOCK_REDIS_USER");
    if (!user.empty()) {
        config.user = user;
    }
    std::string password = ReadEnvironment("DISTLOCK_REDIS_PASSWORD");
    if (!password.empty()) {
        config.password = password;
    }

    config.port = ReadIntegerEnvironment("DISTLOCK_REDIS_PORT", 6379, 1, 65535);
    config.db = ReadIntegerEnvironment("DISTLOCK_REDIS_DB", 0, 0, 1024 * 1024);

    return config;
}
