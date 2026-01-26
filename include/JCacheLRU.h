#pragma once
#include "JCachePolicy.h"
#include "JCacheNode.h"
#include <unordered_map>
#include <memory>

namespace Jcache {

/**
 * @brief LRU（最近最少使用）缓存策略
 * @核心原理：双向链表维护访问顺序（尾部=最近访问）+ 哈希表映射key到节点
 * @淘汰规则：缓存满时，淘汰链表头部节点（最久未访问）
 */
template<typename Key, typename Value>
class JCacheLRU : public JCachePolicy<Key, Value>
{
public:
    using Base = JCachePolicy<Key, Value>;
    using NodeType = JcacheNode<Key, Value>;
    using NodePtr = typename NodeType::Ptr;
    using NodeUtil = JCacheNodeUtil<Key, Value>;

    /**
     * @brief 构造函数（指定缓存容量）
     * @param capacity 缓存最大容量（无符号数，避免负数）
     */
    explicit JCacheLRU(size_t capacity)
        : capacity_(capacity)
        , size_(0)
    {
        // 初始化哨兵节点：头/尾哨兵，简化链表边界操作
        head_ = NodeUtil::create_sentinel_node();
        tail_ = NodeUtil::create_sentinel_node();
        head_->set_next(tail_);
        tail_->set_prev(head_);
    }

    /**
     * @brief 插入/更新缓存（LRU核心逻辑）
     * @高级语法：移动语义+哈希表O(1)查找，保证插入性能
     */
    void put(Key&& key, Value&& value) override
    {
        // 1. 检查key是否已存在：存在则更新值+移到链表尾部（标记为最近访问）
        auto it = key_to_node_.find(key);
        if (it != key_to_node_.end()) {
            auto node = it->second;
            node->set_value(std::move(value)); // 移动更新值，避免拷贝
            make_recent(node);                // 移到尾部
            return;
        }

        // 2. 缓存满：淘汰最久未访问节点（链表头部）
        if (size_ >= capacity_) {
            evict_least_recent();
        }

        // 3. 创建新节点+插入哈希表+插入链表尾部
        auto new_node = std::make_shared<NodeType>(std::move(key), std::move(value));
        key_to_node_[new_node->get_key()] = new_node;
        NodeUtil::insert_to_tail(new_node, tail_);
        ++size_;
    }

    /**
     * @brief 获取缓存（命中则移到尾部，标记为最近访问）
     */
    bool get(const Key& key, Value& value) override
    {
        auto it = key_to_node_.find(key);
        if (it == key_to_node_.end()) {
            return false; // 未命中
        }

        // 命中：更新访问顺序+拷贝值到输出参数
        auto node = it->second;
        value = node->get_value();
        make_recent(node);
        return true;
    }

    /**
     * @brief 主动删除缓存项
     */
    void remove(const Key& key) override
    {
        auto it = key_to_node_.find(key);
        if (it == key_to_node_.end()) {
            return;
        }

        // 从链表移除+哈希表删除+大小减1
        auto node = it->second;
        NodeUtil::remove_node(node);
        key_to_node_.erase(it);
        --size_;
    }

    /**
     * @brief 获取当前缓存大小（const成员函数）
     */
    size_t size() const override { return size_; }

    /**
     * @brief 获取缓存最大容量
     */
    size_t capacity() const override { return capacity_; }

    /**
     * @brief 清空缓存
     * @高级语法：哈希表clear+链表重置+大小归零
     */
    void clear() override
    {
        key_to_node_.clear();
        size_ = 0;
        // 重置哨兵节点关系
        head_->set_next(tail_);
        tail_->set_prev(head_);
    }

private:
    /**
     * @brief 将节点标记为最近访问（移到链表尾部）
     */
    void make_recent(NodePtr node)
    {
        if (!node) return;
        NodeUtil::remove_node(node);    // 先从原位置移除
        NodeUtil::insert_to_tail(node, tail_); // 再插入尾部
    }

    /**
     * @brief 淘汰最久未访问节点（链表头部）
     */
    void evict_least_recent()
    {
        // 头部哨兵的下一个节点是最久未访问节点
        auto least_node = head_->next();
        if (least_node == tail_) {
            return; // 无有效节点
        }

        // 从链表移除+哈希表删除+大小减1
        NodeUtil::remove_node(least_node);
        key_to_node_.erase(least_node->get_key());
        --size_;
    }

private:
    size_t capacity_;                          // 最大容量
    size_t size_;                              // 当前大小
    std::unordered_map<Key, NodePtr> key_to_node_; // key->节点映射（O(1)查找）
    NodePtr head_;                             // 链表头哨兵
    NodePtr tail_;                             // 链表尾哨兵
};

} // namespace Jcache