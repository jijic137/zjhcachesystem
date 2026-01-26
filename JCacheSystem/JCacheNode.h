#pragma once
#include <memory>

namespace Jcache{

template<typename Key,typename Value>
class JcacheNode
{
public:
    using Ptr = std::shared_ptr<JcacheNode>;
    using WeakPtr = std::weak_ptr<JcacheNode>;
    
    JcacheNode(Key&&key,Value&&value)
        : key_(std::move(key))
        , value_(std::move(value))
        , access_count_(1)
        , freq_(1)
    {}
    
    JcacheNode(const JcacheNode&) = delete;

    JcacheNode(JcacheNode&& other) noexcept
        : key_(std::move(other.key))
        , value_(std::move(other.value))
        , access_count_(other.access_count_)
        , freq_(other.freq_)
        , prev_(std::move(other.prev_))
        , next_(std::move(other.next_))
    {}

    JCacheNode& operator=(const JCacheNode&) = delete;
    JCacheNode& operator=(JCacheNode&&) = delete;

    const Key& get_key() const { return key_; }

    Value& get_value() { return value_; }

    const Value& get_value() const { return value_; }

    void set_value(Value&& value) { value_ = std::move(value); }

    // 访问次数相关（LRU-K策略用）
    size_t get_access_count() const { return access_count_; }
    void inc_access_count() { ++access_count_; } // 自增：原子操作？注：此处由上层加锁保证线程安全
    void reset_access_count() { access_count_ = 1; }

    // 访问频率相关（LFU策略用）
    size_t get_freq() const { return freq_; }
    void inc_freq() { ++freq_; }
    void reset_freq() { freq_ = 1; }

    WeakPtr& prev() { return prev_; }
    Ptr& next() { return next_; }

    const WeakPtr& prev() const { return prev_; }
    const Ptr& next() const { return next_; }

    void set_prev(WeakPtr ptr) { prev_ = std::move(ptr); }
    void set_next(Ptr ptr) { next_ = std::move(ptr); }

private:
    /**
     * @brief 成员变量（封装：私有访问，仅通过接口操作）
     * @高级语法解析：
     *  1. key_：const？注：此处未加const，因为移动构造需要修改，
     *     但上层逻辑保证key_一旦初始化就不再修改（哈希表的key不可变）；
     *  2. prev_用WeakPtr：解决循环引用，next_用Ptr：保证后继节点存活（核心设计！）。
     */
    Key key_;
    Value value_;
    size_t access_count_;
    size_t freq_;
    WeakPtr prev_;
    Ptr next_;

};
/**
 * @brief 节点工具类（封装通用操作：DRY原则）
 * @tparam Key 缓存键类型
 * @tparam Value 缓存值类型
 * @note 设计模式：工具类（静态方法），避免代码冗余
 */
template<typename Key,typename Value>
class JCacheNodeUtil
{
public:
    using NodeType = JcacheNode<Key,Value>;
    using NodePtr = typename NodeType::Ptr;

    /**
     * @brief 从双向链表中移除节点（核心操作）
     * @param node 待移除的节点（shared_ptr）
     * @高级语法解析：
     *  1. weak_ptr::lock()：将弱指针转为shared_ptr，
     *     返回空指针如果节点已释放（避免野指针访问，核心安全点）；
     *  2. 双向链表操作：修改前驱节点的next和后继节点的prev，
     *     时间复杂度O(1)（链表的核心优势）；
     *  3. 清空节点指针：避免节点悬空（比如node->next()仍指向原链表）。
     */
    static void remove_node(NodePtr node)
    {
        if (!node) return;
        auto prev = node->prev().lock();
        if (prev) {
            prev->set_next(node->next());
        }

        auto next = node->next();
        if (next) {
            next->set_prev(node->prev());
        }

        node->set_prev(NodeType::WeakPtr{});
        node->set_next(nullptr);
    }

    static void insert_to_tail(NodePtr node,NodePtr tail)
    {
        if(!node || !tail) return;
        auto tail_prev = tail->prev().lock();
        if(tail_prev){
            tail_prev->set_next(node);
        }

        node->set_prev(tail_prev);
        node->set_next(tail);

        tail->set_prev(node);

    }
};


} //namespace Jcache