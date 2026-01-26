#pragma once
#include "JCachePolicy.h"
#include "JCacheNode.h"
#include <unordered_map>
#include <memory>
#include <map>

namespace Jcache {

/**
 * @brief LFU（最不经常使用）缓存策略
 * @核心原理：频率桶（freq->节点链表）+ 哈希表（key->节点）
 * @淘汰规则：缓存满时，淘汰频率最低的节点（若频率相同，淘汰最久未访问的）
 */
template<typename Key, typename Value>
class JCacheLFU : public JCachePolicy<Key, Value>
{
public:
    using Base = JCachePolicy<Key, Value>;
    using NodeType = JcacheNode<Key, Value>;
    using NodePtr = typename NodeType::Ptr;
    using NodeUtil = JCacheNodeUtil<Key, Value>;

    /**
     * @brief 频率桶类型：key=频率，value=该频率下的节点链表（头尾哨兵）
     * @高级语法：std::map有序存储，便于快速找到最小频率
     */
    using FreqBucket = std::pair<NodePtr, NodePtr>; // <head, tail>
    using FreqMap = std::map<size_t, FreqBucket>;

    explicit JCacheLFU(size_t capacity)
        : capacity_(capacity)
        , size_(0)
        , min_freq_(1)
    {}

    /**
     * @brief 插入/更新缓存（LFU核心逻辑）
     */
    void put(Key&& key, Value&& value) override
    {
        // 1. key已存在：更新值+增加频率
        auto it = key_to_node_.find(key);
        if (it != key_to_node_.end()) {
            auto node = it->second;
            node->set_value(std::move(value));
            inc_node_freq(node);
            return;
        }

        // 2. 缓存满：淘汰频率最低的节点
        if (size_ >= capacity_) {
            evict_least_freq();
        }

        // 3. 创建新节点（频率=1）+ 插入频率桶+哈希表
        auto new_node = std::make_shared<NodeType>(std::move(key), std::move(value));
        key_to_node_[new_node->get_key()] = new_node;
        add_node_to_freq_bucket(1, new_node);
        min_freq_ = 1; // 新节点频率为1，更新最小频率
        ++size_;
    }

    /**
     * @brief 获取缓存（命中则增加频率）
     */
    bool get(const Key& key, Value& value) override
    {
        auto it = key_to_node_.find(key);
        if (it == key_to_node_.end()) {
            return false;
        }

        auto node = it->second;
        value = node->get_value();
        inc_node_freq(node); // 增加访问频率
        return true;
    }

    void remove(const Key& key) override
    {
        auto it = key_to_node_.find(key);
        if (it == key_to_node_.end()) {
            return;
        }

        auto node = it->second;
        size_t freq = node->get_freq();
        // 从频率桶移除节点
        remove_node_from_freq_bucket(freq, node);
        // 清理空频率桶
        clean_empty_freq_bucket(freq);
        // 哈希表删除+大小减1
        key_to_node_.erase(it);
        --size_;
    }

    size_t size() const override { return size_; }

    size_t capacity() const override { return capacity_; }

    void clear() override
    {
        key_to_node_.clear();
        freq_map_.clear();
        size_ = 0;
        min_freq_ = 1;
    }

private:
    /**
     * @brief 增加节点频率（核心操作）
     * @步骤：1. 从原频率桶移除 2. 频率+1 3. 插入新频率桶 4. 清理空桶 5. 更新min_freq
     */
    void inc_node_freq(NodePtr node)
    {
        if (!node) return;
        size_t old_freq = node->get_freq();
        // 1. 从原频率桶移除
        remove_node_from_freq_bucket(old_freq, node);
        // 2. 频率+1
        node->inc_freq();
        size_t new_freq = old_freq + 1;
        // 3. 插入新频率桶
        add_node_to_freq_bucket(new_freq, node);
        // 4. 清理原频率桶（空则删除）
        clean_empty_freq_bucket(old_freq);
        // 5. 更新最小频率（若原频率是min_freq且桶空，则min_freq+1）
        if (old_freq == min_freq_ && !freq_map_.count(old_freq)) {
            min_freq_ = new_freq;
        }
    }

    /**
     * @brief 将节点添加到指定频率桶
     * @note 频率桶内用双向链表维护，尾部为最近访问（同LRU，处理同频率淘汰）
     */
    void add_node_to_freq_bucket(size_t freq, NodePtr node)
    {
        // 频率桶不存在：创建新桶（头尾哨兵）
        if (!freq_map_.count(freq)) {
            auto head = NodeUtil::create_sentinel_node();
            auto tail = NodeUtil::create_sentinel_node();
            head->set_next(tail);
            tail->set_prev(head);
            freq_map_[freq] = {head, tail};
        }

        // 插入到频率桶的链表尾部
        auto& bucket = freq_map_[freq];
        NodeUtil::insert_to_tail(node, bucket.second);
    }

    /**
     * @brief 从指定频率桶移除节点
     */
    void remove_node_from_freq_bucket(size_t freq, NodePtr node)
    {
        if (!freq_map_.count(freq)) return;
        NodeUtil::remove_node(node);
    }

    /**
     * @brief 清理空频率桶（无有效节点则删除）
     */
    void clean_empty_freq_bucket(size_t freq)
    {
        auto it = freq_map_.find(freq);
        if (it == freq_map_.end()) return;

        auto& bucket = it->second;
        auto head = bucket.first;
        auto tail = bucket.second;
        // 桶内无有效节点（哨兵直接相连）
        if (head->next() == tail) {
            freq_map_.erase(it);
        }
    }

    /**
     * @brief 淘汰频率最低的节点（min_freq桶的头部节点）
     */
    void evict_least_freq()
    {
        if (!freq_map_.count(min_freq_)) return;

        auto& bucket = freq_map_[min_freq_];
        auto head = bucket.first;
        // 频率桶内最久未访问的节点（头部哨兵的下一个）
        auto least_node = head->next();
        if (least_node == bucket.second) {
            return;
        }

        // 从频率桶移除+哈希表删除+大小减1
        remove_node_from_freq_bucket(min_freq_, least_node);
        key_to_node_.erase(least_node->get_key());
        --size_;
        // 清理空频率桶
        clean_empty_freq_bucket(min_freq_);
    }

private:
    size_t capacity_;                          // 最大容量
    size_t size_;                              // 当前大小
    size_t min_freq_;                          // 当前最小频率（优化查找）
    std::unordered_map<Key, NodePtr> key_to_node_; // key->节点映射
    FreqMap freq_map_;                         // 频率->节点链表映射
};

} // namespace Jcache