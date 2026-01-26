// 必须包含JCache.h（核心头文件，汇总所有缓存策略和命名空间）
#include "JCache.h"
// 必须包含iostream和string（用于输出和字符串类型）
#include <iostream>
#include <string>

// 主函数入口
int main() {
    // ========== LRU策略测试 ==========
    std::cout << "=== LRU Cache Test ===" << std::endl;
    // 正确使用Jcache命名空间 + CacheType枚举
    Jcache::JCache<int, std::string> lru_cache(Jcache::CacheType::LRU, 3);
    lru_cache.put(1, "value1");
    lru_cache.put(2, "value2");
    lru_cache.put(3, "value3");
    std::cout << "LRU size: " << lru_cache.size() << std::endl; // 输出3

    // 定义value变量，用于接收缓存值
    std::string value;
    // 获取key=1，验证命中
    if (lru_cache.get(1, value)) {
        std::cout << "Get key=1: " << value << std::endl; // 输出value1
    }

    // 插入key=4，触发LRU淘汰（淘汰key=2）
    lru_cache.put(4, "value4");
    if (!lru_cache.get(2, value)) {
        std::cout << "Key=2 evicted (LRU)" << std::endl; // 输出淘汰提示
    }

    // ========== LFU策略测试 ==========
    std::cout << "\n=== LFU Cache Test ===" << std::endl;
    Jcache::JCache<int, std::string> lfu_cache(Jcache::CacheType::LFU, 3);
    lfu_cache.put(1, "a");
    lfu_cache.put(2, "b");
    lfu_cache.put(3, "c");
    // 增加key=1的访问频率（2次）
    lfu_cache.get(1, value);
    lfu_cache.get(1, value);
    // 增加key=2的访问频率（1次）
    lfu_cache.get(2, value);

    // 插入key=4，触发LFU淘汰（淘汰频率最低的key=3）
    lfu_cache.put(4, "d");
    if (!lfu_cache.get(3, value)) {
        std::cout << "Key=3 evicted (LFU)" << std::endl; // 输出淘汰提示
    }

    // ========== LRU-K策略测试 ==========
    std::cout << "\n=== LRU-K Cache Test (K=2) ===" << std::endl;
    // 直接创建LRU-K实例（避免调用私有方法get_policy()）
    Jcache::JCacheLRUK<int, std::string> lruk_cache(2, 2); // 容量2，K=2
    // 第一次访问key=1：加入历史区
    lruk_cache.get(1, value);
    std::cout << "LRU-K history size: " << lruk_cache.history_size() << std::endl; // 输出1
    // 第二次访问key=1：达到K=2，移入缓存区
    lruk_cache.get(1, value);
    std::cout << "LRU-K cache size: " << lruk_cache.size() << std::endl; // 输出1

    return 0;
}