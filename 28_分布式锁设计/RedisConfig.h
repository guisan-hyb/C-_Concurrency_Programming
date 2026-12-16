#pragma once

#include <string>

struct RedisConfig {
    std::string host = "127.0.0.1";
    int port = 6379;
    std::string user = "default";
    std::string password;
    int db = 0;
};

RedisConfig LoadRedisConfig();
