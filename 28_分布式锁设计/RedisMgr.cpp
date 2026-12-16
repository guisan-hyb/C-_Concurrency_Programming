#include "RedisMgr.h"
#include "RedisConfig.h"

#include <chrono>
#include <exception>
#include <iostream>

RedisMgr* RedisMgr::GetInst() {
    static RedisMgr instance;
    return &instance;
}

RedisMgr::RedisMgr() {
    try {
        RedisConfig config = LoadRedisConfig();

        sw::redis::ConnectionOptions conn_opts;
        conn_opts.host = config.host;
        conn_opts.port = config.port;
        conn_opts.user = config.user;
        if (!config.password.empty()) {
            conn_opts.password = config.password;
        }
        conn_opts.db = config.db;
        conn_opts.connect_timeout = std::chrono::milliseconds(500);
        conn_opts.socket_timeout = std::chrono::milliseconds(500);

        sw::redis::ConnectionPoolOptions pool_opts;
        pool_opts.size = 5;
        pool_opts.wait_timeout = std::chrono::milliseconds(500);
        pool_opts.connection_lifetime = std::chrono::minutes(5);

        _redis = std::make_unique<sw::redis::Redis>(conn_opts, pool_opts);
        std::cout << "Redis client created: " << config.host << ":" << config.port
                  << std::endl;
    }
    catch (const std::exception& e) {
        std::cerr << "Redis init failed: " << e.what() << std::endl;
    }
}

RedisMgr::~RedisMgr() {
}

bool RedisMgr::CheckRedis() {
    if (!_redis) {
        std::cerr << "Redis client is not initialized" << std::endl;
        return false;
    }
    return true;
}

bool RedisMgr::Ping() {
    try {
        if (!CheckRedis()) {
            return false;
        }
        _redis->ping();
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "PING error: " << e.what() << std::endl;
        return false;
    }
}

bool RedisMgr::Get(const std::string& key, std::string& val) {
    try {
        if (!CheckRedis()) {
            return false;
        }

        auto res_val = _redis->get(key);
        if (res_val) {
            val = *res_val;
            return true;
        }
        return false;
    }
    catch (const std::exception& e) {
        std::cerr << "GET error: " << e.what() << std::endl;
        return false;
    }
}

bool RedisMgr::Set(const std::string& key, const std::string& val) {
    try {
        if (!CheckRedis()) {
            return false;
        }
        _redis->set(key, val);
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "SET error: " << e.what() << std::endl;
        return false;
    }
}

bool RedisMgr::Del(const std::string& key) {
    try {
        if (!CheckRedis()) {
            return false;
        }
        _redis->del(key);
        return true;
    }
    catch (const std::exception& e) {
        std::cerr << "DEL error: " << e.what() << std::endl;
        return false;
    }
}

bool RedisMgr::ExistsKey(const std::string& key) {
    try {
        if (!CheckRedis()) {
            return false;
        }
        return _redis->exists(key) > 0;
    }
    catch (const std::exception& e) {
        std::cerr << "EXISTS error: " << e.what() << std::endl;
        return false;
    }
}

bool RedisMgr::SetNxWithExpire(const std::string& key,
                               const std::string& val,
                               std::chrono::seconds ttl) {
    try {
        if (!CheckRedis()) {
            return false;
        }
        if (ttl.count() <= 0) {
            return false;
        }

        // 对应 Redis 的 SET key val NX PX ttl。
        return _redis->set(key, val, ttl, sw::redis::UpdateType::NOT_EXIST);
    }
    catch (const std::exception& e) {
        std::cerr << "SET NX error: " << e.what() << std::endl;
        return false;
    }
}

bool RedisMgr::CompareAndDel(const std::string& key, const std::string& val) {
    static const char* lua_script =
        "if redis.call('get', KEYS[1]) == ARGV[1] then "
        "    return redis.call('del', KEYS[1]) "
        "else "
        "    return 0 "
        "end";

    try {
        if (!CheckRedis()) {
            return false;
        }
        long long removed =
            _redis->eval<long long>(lua_script, {key}, {val});
        return removed == 1;
    }
    catch (const std::exception& e) {
        std::cerr << "EVAL error: " << e.what() << std::endl;
        return false;
    }
}
