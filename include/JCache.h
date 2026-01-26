#pragma once
#include "JCachePolicy.h"
#include "JCacheLRU.h"
#include "JCacheLFU.h"
#include "JCacheLRUK.h"
#include <memory>
#include <string>
// 修复点：添加stdexcept头文件，支持std::invalid_argument
#include <stdexcept>

namespace Jcache {

/**
 * @brief 缓存类型枚举（策略选择）
 */
enum class CacheType {
    LRU,    // 最近最少使用
    LFU,    // 最不经常使用
    LRU_K   // LRU-K（K=3）
};

/**
 * @brief 缓存主类（组合模式，封装策略实现）
 * @设计：对外提供统一接口，内部适配不同策略
 */
template<typename Key, typename Value>
class JCache
{
public:
    /**
     * @brief 构造函数（指定策略+容量）
     * @param type 缓存策略类型
     * @param capacity 缓存容量
     * @param k LRU-K的K值（仅LRU-K生效）
     */
    JCache(CacheType type, size_t capacity, size_t k = 3)
    {
        switch (type) {
            case CacheType::LRU:
                // C++11兼容：用reset+new替代make_unique（C++14特性）
                policy_.reset(new JCacheLRU<Key, Value>(capacity));
                break;
            case CacheType::LFU:
                policy_.reset(new JCacheLFU<Key, Value>(capacity));
                break;
            case CacheType::LRU_K:
                policy_.reset(new JCacheLRUK<Key, Value>(capacity, k));
                break;
            default:
                throw std::invalid_argument("unsupported cache type");
        }
    }

    // 转发到策略接口：插入/更新缓存
    void put(Key&& key, Value&& value) { policy_->put(std::move(key), std::move(value)); }
    void put(const Key& key, const Value& value) { policy_->put(key, value); }

    // 转发到策略接口：获取缓存
    bool get(const Key& key, Value& value) { return policy_->get(key, value); }
    Value get(const Key& key) { return policy_->get(key); }

    // 转发到策略接口：主动删除
    void remove(const Key& key) { policy_->remove(key); }

    // 转发到策略接口：获取大小/容量
    size_t size() const { return policy_->size(); }
    size_t capacity() const { return policy_->capacity(); }

    // 转发到策略接口：清空缓存
    void clear() { policy_->clear(); }

private:
    std::unique_ptr<JCachePolicy<Key, Value>> policy_; // 策略对象（多态）
};

} // namespace Jcache