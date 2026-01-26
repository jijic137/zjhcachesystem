#pragma once
#include "JCachePolicy.h"
#include "JCacheNode.h"
#include <unordered_map>
#include <memory>

namespace Jcache {

/**
 * @brief LRU-K（最近最少使用-K次）缓存策略
 * @核心原理：
 *  1. 访问历史区：存储访问次数<K的节点（淘汰最久未访问）
 *  2. 缓存区：存储访问次数>=K的节点（淘汰最久未访问）
 * @淘汰规则：
 *  - 访问历史区满：淘汰历史区最久未访问节点
 *  - 缓存区满：淘汰缓存区最久未访问节点
 */
template<typename Key, typename Value>
class JCacheLRUK : public JCachePolicy<Key, Value>
{
public:
    using Base = JCachePolicy<Key, Value>;
    using NodeType = JcacheNode<Key, Value>;
    using NodePtr = typename NodeType::Ptr;
    using NodeUtil = JCacheNodeUtil<Key, Value>;

    /**
     * @brief 构造函数
     * @param capacity 缓存区最大容量
     * @param k 触发缓存的最小访问次数（默认3）
     * @param history_capacity 访问历史区容量（默认2*capacity）
     */
    JCacheLRUK(size_t capacity, size_t k = 3, size_t history_capacity = 0)
        : cache_capacity_(capacity)
        , k_(k)
        , history_capacity_(history_capacity == 0 ? 2 * capacity : history_capacity)
        , cache_size_(0)
        , history_size_(0)
    {
        // 初始化缓存区哨兵节点
        cache_head_ = NodeUtil::create_sentinel_node();
        cache_tail_ = NodeUtil::create_sentinel_node();
        cache_head_->set_next(cache_tail_);
        cache_tail_->set_prev(cache_head_);

        // 初始化访问历史区哨兵节点
        history_head_ = NodeUtil::create_sentinel_node();
        history_tail_ = NodeUtil::create_sentinel_node();
        history_head_->set_next(history_tail_);
        history_tail_->set_prev(history_head_);
    }

    void put(Key&& key, Value&& value) override
    {
        // 1. 检查缓存区是否存在：存在则更新值+移到尾部
        auto cache_it = cache_key_to_node_.find(key);
        if (cache_it != cache_key_to_node_.end()) {
            auto node = cache_it->second;
            node->set_value(std::move(value));
            make_cache_recent(node);
            return;
        }

        // 2. 检查历史区是否存在：存在则增加访问次数
        auto history_it = history_key_to_node_.find(key);
        if (history_it != history_key_to_node_.end()) {
            auto node = history_it->second;
            node->inc_access_count();
            // 访问次数达到K：移到缓存区
            if (node->get_access_count() >= k_) {
                // 从历史区移除
                NodeUtil::remove_node(node);
                history_key_to_node_.erase(history_it);
                --history_size_;

                // 缓存区满：淘汰缓存区最久未访问节点
                if (cache_size_ >= cache_capacity_) {
                    evict_least_recent_cache();
                }

                // 插入缓存区
                cache_key_to_node_[key] = node;
                NodeUtil::insert_to_tail(node, cache_tail_);
                node->reset_access_count(); // 重置访问次数
                ++cache_size_;
            } else {
                // 未达K：更新历史区访问顺序
                make_history_recent(node);
            }
            return;
        }

        // 3. 全新key：插入历史区
        // 历史区满：淘汰历史区最久未访问节点
        if (history_size_ >= history_capacity_) {
            evict_least_recent_history();
        }

        // 创建新节点+插入历史区
        auto new_node = std::make_shared<NodeType>(std::move(key), std::move(value));
        history_key_to_node_[new_node->get_key()] = new_node;
        NodeUtil::insert_to_tail(new_node, history_tail_);
        ++history_size_;
    }

    bool get(const Key& key, Value& value) override
    {
        // 1. 检查缓存区：命中则更新访问顺序
        auto cache_it = cache_key_to_node_.find(key);
        if (cache_it != cache_key_to_node_.end()) {
            auto node = cache_it->second;
            value = node->get_value();
            make_cache_recent(node);
            return true;
        }

        // 2. 检查历史区：命中则增加访问次数
        auto history_it = history_key_to_node_.find(key);
        if (history_it != history_key_to_node_.end()) {
            auto node = history_it->second;
            node->inc_access_count();
            make_history_recent(node);
            // 访问次数达到K：移到缓存区
            if (node->get_access_count() >= k_) {
                // 从历史区移除
                NodeUtil::remove_node(node);
                history_key_to_node_.erase(history_it);
                --history_size_;

                // 缓存区满：淘汰
                if (cache_size_ >= cache_capacity_) {
                    evict_least_recent_cache();
                }

                // 插入缓存区
                cache_key_to_node_[key] = node;
                NodeUtil::insert_to_tail(node, cache_tail_);
                node->reset_access_count();
                ++cache_size_;
            }
            value = node->get_value();
            return true;
        }

        // 未命中
        return false;
    }

    void remove(const Key& key) override
    {
        // 移除缓存区节点
        auto cache_it = cache_key_to_node_.find(key);
        if (cache_it != cache_key_to_node_.end()) {
            auto node = cache_it->second;
            NodeUtil::remove_node(node);
            cache_key_to_node_.erase(cache_it);
            --cache_size_;
            return;
        }

        // 移除历史区节点
        auto history_it = history_key_to_node_.find(key);
        if (history_it != history_key_to_node_.end()) {
            auto node = history_it->second;
            NodeUtil::remove_node(node);
            history_key_to_node_.erase(history_it);
            --history_size_;
        }
    }

    size_t size() const override { return cache_size_; }

    size_t capacity() const override { return cache_capacity_; }

    void clear() override
    {
        // 清空缓存区
        cache_key_to_node_.clear();
        cache_size_ = 0;
        cache_head_->set_next(cache_tail_);
        cache_tail_->set_prev(cache_head_);

        // 清空历史区
        history_key_to_node_.clear();
        history_size_ = 0;
        history_head_->set_next(history_tail_);
        history_tail_->set_prev(history_head_);
    }

    /**
     * @brief 获取访问历史区大小（扩展接口）
     */
    size_t history_size() const { return history_size_; }

    /**
     * @brief 获取K值（扩展接口）
     */
    size_t get_k() const { return k_; }

private:
    /**
     * @brief 更新缓存区节点为最近访问
     */
    void make_cache_recent(NodePtr node)
    {
        if (!node) return;
        NodeUtil::remove_node(node);
        NodeUtil::insert_to_tail(node, cache_tail_);
    }

    /**
     * @brief 更新历史区节点为最近访问
     */
    void make_history_recent(NodePtr node)
    {
        if (!node) return;
        NodeUtil::remove_node(node);
        NodeUtil::insert_to_tail(node, history_tail_);
    }

    /**
     * @brief 淘汰缓存区最久未访问节点
     */
    void evict_least_recent_cache()
    {
        auto least_node = cache_head_->next();
        if (least_node == cache_tail_) return;

        NodeUtil::remove_node(least_node);
        cache_key_to_node_.erase(least_node->get_key());
        --cache_size_;
    }

    /**
     * @brief 淘汰历史区最久未访问节点
     */
    void evict_least_recent_history()
    {
        auto least_node = history_head_->next();
        if (least_node == history_tail_) return;

        NodeUtil::remove_node(least_node);
        history_key_to_node_.erase(least_node->get_key());
        --history_size_;
    }

private:
    size_t cache_capacity_;          // 缓存区容量
    size_t k_;                       // 触发缓存的访问次数阈值
    size_t history_capacity_;        // 历史区容量
    size_t cache_size_;              // 缓存区当前大小
    size_t history_size_;            // 历史区当前大小

    std::unordered_map<Key, NodePtr> cache_key_to_node_;  // 缓存区key->节点
    std::unordered_map<Key, NodePtr> history_key_to_node_;// 历史区key->节点

    NodePtr cache_head_;             // 缓存区头哨兵
    NodePtr cache_tail_;             // 缓存区尾哨兵
    NodePtr history_head_;           // 历史区头哨兵
    NodePtr history_tail_;           // 历史区尾哨兵
};

} // namespace Jcache