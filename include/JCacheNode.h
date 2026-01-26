#pragma once
#include <memory>

namespace Jcache {

template<typename Key, typename Value>
class JcacheNode
{
public:
    using Ptr = std::shared_ptr<JcacheNode>;
    using WeakPtr = std::weak_ptr<JcacheNode>;
    
    /**
     * @brief 移动构造函数（核心性能优化）
     * @高级语法：右值引用+std::move，转移资源所有权，O(1)开销
     */
    JcacheNode(Key&& key, Value&& value)
        : key_(std::move(key))
        , value_(std::move(value))
        , access_count_(1)
        , freq_(1)
    {}
    
    // 禁用拷贝构造（避免浅拷贝+资源重复释放）
    JcacheNode(const JcacheNode&) = delete;

    /**
     * @brief 移动构造（节点转移时使用）
     * @高级语法：noexcept保证不抛异常，适配STL容器的移动语义要求
     */
    JcacheNode(JcacheNode&& other) noexcept
        : key_(std::move(other.key_))
        , value_(std::move(other.value_))
        , access_count_(other.access_count_)
        , freq_(other.freq_)
        , prev_(std::move(other.prev_))
        , next_(std::move(other.next_))
    {}

    // 禁用拷贝赋值和移动赋值（节点一旦创建，核心属性不可修改）
    JcacheNode& operator=(const JcacheNode&) = delete;
    JcacheNode& operator=(JcacheNode&&) = delete;

    // 只读接口：const成员函数保证常量正确性
    const Key& get_key() const { return key_; }
    Value& get_value() { return value_; }
    const Value& get_value() const { return value_; }

    // 移动语义更新value，避免拷贝大对象
    void set_value(Value&& value) { value_ = std::move(value); }

    // LRU-K策略：访问次数管理
    size_t get_access_count() const { return access_count_; }
    void inc_access_count() { ++access_count_; } // 上层加锁保证线程安全
    void reset_access_count() { access_count_ = 1; }

    // LFU策略：访问频率管理
    size_t get_freq() const { return freq_; }
    void inc_freq() { ++freq_; }
    void reset_freq() { freq_ = 1; }

    // 链表指针操作（双向链表核心）
    WeakPtr& prev() { return prev_; }
    Ptr& next() { return next_; }
    const WeakPtr& prev() const { return prev_; }
    const Ptr& next() const { return next_; }

    void set_prev(WeakPtr ptr) { prev_ = std::move(ptr); }
    void set_next(Ptr ptr) { next_ = std::move(ptr); }

private:
    /**
     * @核心设计解析：
     * 1. key_：不设const，因移动构造需要修改，但上层逻辑保证初始化后不可变；
     * 2. prev_用WeakPtr：解决循环引用（prev->next->prev 导致shared_ptr计数无法归零）；
     * 3. next_用Ptr：保证后继节点存活，链表不中断；
     * 4. access_count_/freq_：分别适配LRU-K/LFU策略，按需使用，避免冗余。
     */
    Key key_;
    Value value_;
    size_t access_count_; // LRU-K：累计访问次数
    size_t freq_;         // LFU：访问频率
    WeakPtr prev_;        // 前驱（弱引用）
    Ptr next_;            // 后继（强引用）
};

/**
 * @brief 链表操作工具类（DRY原则：封装通用操作，避免代码冗余）
 * @设计模式：静态工具类，无状态，仅提供通用接口
 */
template<typename Key, typename Value>
class JCacheNodeUtil
{
public:
    using NodeType = JcacheNode<Key, Value>;
    using NodePtr = typename NodeType::Ptr;

    /**
     * @brief 从双向链表中移除节点（O(1)时间复杂度）
     * @高级语法：weak_ptr::lock() 安全转换为shared_ptr，避免野指针
     */
    static void remove_node(NodePtr node)
    {
        if (!node) return;

        // 前驱节点存在：更新其next指针
        auto prev_node = node->prev().lock();
        if (prev_node) {
            prev_node->set_next(node->next());
        }

        // 后继节点存在：更新其prev指针
        auto next_node = node->next();
        if (next_node) {
            next_node->set_prev(node->prev());
        }

        // 清空当前节点的指针，避免悬空引用
        // 修复点1：添加typename声明依赖类型 + 改用()初始化（兼容C++11）
        node->set_prev(typename NodeType::WeakPtr());
        // 修复点2：显式构造NodePtr，避免空指针语法兼容问题
        node->set_next(NodePtr(nullptr));
    }

    /**
     * @brief 将节点插入到链表尾部（LRU常用：尾部为最近访问）
     * @param node 待插入节点
     * @param tail 链表尾节点（哨兵节点，简化边界处理）
     */
    static void insert_to_tail(NodePtr node, NodePtr tail)
    {
        if (!node || !tail) return;

        // 获取尾节点的原前驱
        auto tail_prev = tail->prev().lock();
        if (tail_prev) {
            tail_prev->set_next(node); // 原前驱指向新节点
        }

        // 设置新节点的前驱和后继
        node->set_prev(tail_prev);
        node->set_next(tail);

        // 更新尾节点的前驱为新节点
        tail->set_prev(node);
    }

    /**
     * @brief 创建哨兵节点（链表头尾哨兵，避免空指针判断）
     * @高级语法：std::make_shared 安全创建shared_ptr，避免内存泄漏
     */
    static NodePtr create_sentinel_node()
    {
        // 空key/value的哨兵节点，仅用于链表边界
        return std::make_shared<NodeType>(Key{}, Value{});
    }
};

} // namespace Jcache