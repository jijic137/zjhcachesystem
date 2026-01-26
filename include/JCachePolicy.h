#pragma once
#include <cstddef> // size_t

namespace Jcache {

/**
 * @brief 缓存策略抽象基类（接口层）
 * @设计模式：接口隔离模式，所有缓存策略实现此接口
 * @泛型约束：Key需支持hash和==，Value需支持移动语义+默认构造
 */
template<typename Key, typename Value>
class JCachePolicy 
{
public:
    /**
     * @brief 虚析构函数（多态析构核心）
     * @高级语法：=default 显式默认析构，保证多态删除时派生类资源释放
     */
    virtual ~JCachePolicy() = default;

    /**
     * @brief 插入/更新缓存（右值版本，高性能）
     * @高级语法：右值引用（&&）接收临时对象，避免拷贝开销
     */
    virtual void put(Key&& key, Value&& value) = 0;

    /**
     * @brief 插入/更新缓存（左值版本，兼容常规调用）
     * @高级语法：函数重载+std::move，统一转发到右值版本，避免代码冗余
     */
    virtual void put(const Key& key, const Value& value) 
    {
        // 拷贝构造临时对象，再转为右值，复用右值版本逻辑
        put(Key{key}, Value{value});
    }

    /**
     * @brief 获取缓存（输出参数版本，高性能）
     * @param key 缓存键
     * @param value 输出参数：存储获取到的值
     * @return bool 命中返回true，否则false
     * @高级语法：输出参数避免大对象返回拷贝，符合C++性能最佳实践
     */
    virtual bool get(const Key& key, Value& value) = 0;

    /**
     * @brief 获取缓存（返回值版本，简化调用）
     * @高级语法：RVO（返回值优化），编译器自动消除拷贝
     */
    virtual Value get(const Key& key) 
    {
        Value value{}; // C++11列表初始化，零初始化
        get(key, value);
        return value;
    }

    /**
     * @brief 主动删除缓存项（可选实现）
     * @设计：非纯虚函数，适配不需要主动删除的策略
     */
    virtual void remove(const Key& key) {}

    /**
     * @brief 获取当前缓存大小（const成员函数，保证常量正确性）
     */
    virtual size_t size() const = 0;

    /**
     * @brief 获取缓存最大容量
     */
    virtual size_t capacity() const = 0;

    /**
     * @brief 清空缓存（纯虚函数，强制实现）
     */
    virtual void clear() = 0;
};

} // namespace Jcache