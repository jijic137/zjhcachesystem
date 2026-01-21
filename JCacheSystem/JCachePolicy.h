#pragma once

/**
 * @file JCachePolicy.h
 * @brief 缓存策略抽象基类（接口层）
 * @author 计算机学生专用注释版
 * @date 2026-01-21
 * @note 核心高级语法：纯虚函数、虚析构、函数重载、右值引用、模板特化基础
 */

// 命名空间封装：避免全局命名冲突（C++工程化核心准则）
namespace Jcache {

/**
 * @brief 缓存策略基类（抽象接口）
 * @tparam Key 缓存键类型（模板参数：C++泛型编程核心）
 *         要求：支持std::hash<Key>（哈希）、operator==（比较），自定义类型需重载
 * @tparam Value 缓存值类型
 *         要求：支持默认构造Value{}、移动语义（提升性能）
 * @note 设计模式：接口隔离模式（所有缓存策略实现此接口）
 */
template<typename Key, typename Value>  // 类模板：泛型编程，适配任意键值类型
class JCachePolicy 
{
public:
    /**
     * @brief 虚析构函数（C++高级语法：多态析构核心）
     * @高级语法解析：
     *  1. virtual：基类析构必须加virtual，否则基类指针指向派生类对象时，
     *     析构只会调用基类析构，导致派生类资源泄漏（多态析构）；
     *  2. =default：C++11显式默认函数，告诉编译器生成默认析构，
     *     相比隐式默认析构，更清晰且避免编译器优化差异；
     *  3. 析构函数不抛异常：符合C++异常安全最佳实践。
     */
    virtual ~JCachePolicy() = default;

    /**
     * @brief 插入/更新缓存项（纯虚函数：接口强制实现）
     * @param key 缓存键（右值引用：C++11核心优化）
     * @param value 缓存值（右值引用）
     * @高级语法解析：
     *  1. 纯虚函数（=0）：仅声明接口，无实现，强制派生类重写，
     *     使JCachePolicy成为「抽象类」，无法实例化（接口层设计）；
     *  2. 右值引用（&&）：接收临时对象（如字面量、std::move后的对象），
     *     避免拷贝开销（比如std::string的字符数组拷贝）；
     *  3. 移动语义：配合std::move使用，转移资源所有权而非拷贝，O(1)时间复杂度。
     */
    virtual void put(Key&& key, Value&& value) = 0;

    /**
     * @brief 重载put（左值版本：兼容普通传参）
     * @param key 缓存键（左值引用：const& 避免拷贝+保证只读）
     * @param value 缓存值（左值引用）
     * @高级语法解析：
     *  1. 函数重载：根据参数类型（左值/右值）匹配不同版本，
     *     对用户透明，同时兼顾性能（右值）和易用性（左值）；
     *  2. const&：左值引用加const，保证不会修改传入的参数，
     *     且能接收const对象和字面量（常量左值）；
     *  3. Key{key}：拷贝构造临时对象，再通过std::move转为右值，
     *     统一调用右值版本，避免代码冗余（DRY原则）。
     */
    virtual void put(const Key& key, const Value& value) 
    {
        put(Key{key}, Value{value}); // 拷贝构造+移动，兼容左值传参
    }

    /**
     * @brief 获取缓存项（输出参数版本：高性能设计）
     * @param key 缓存键（const& 避免拷贝）
     * @param value 输出参数：存储获取到的缓存值（引用传递）
     * @return bool true=命中，false=未命中
     * @高级语法解析：
     *  1. 输出参数（Value&）：相比返回值，避免大对象的拷贝开销，
     *     尤其适合std::string、std::vector等复杂类型；
     *  2. 纯虚函数：强制派生类实现核心获取逻辑，保证接口一致性。
     */
    virtual bool get(const Key& key, Value& value) = 0;

    /**
     * @brief 获取缓存项（返回值版本：简化调用）
     * @param key 缓存键（const&）
     * @return Value 缓存值（未命中返回默认构造值）
     * @高级语法解析：
     *  1. 复用设计：调用输出参数版本，避免重复实现核心逻辑；
     *  2. 默认构造（Value{}）：C++11列表初始化，
     *     对内置类型（int）初始化为0，对自定义类型调用默认构造函数；
     *  3. 返回值优化（RVO）：编译器自动优化返回值的拷贝，
     *     即使Value是大对象，也不会有额外开销（C++11起强制优化）。
     */
    virtual Value get(const Key& key) 
    {
        Value value{}; // C++11列表初始化（零初始化）
        get(key, value);
        return value;
    }

    /**
     * @brief 主动删除指定缓存项（可选实现）
     * @param key 缓存键（const&）
     * @高级语法解析：
     *  1. 空实现的虚函数：非纯虚，派生类可选择是否重写，
     *     适合「可选功能」的接口设计（比如部分缓存策略不需要主动删除）；
     *  2. 接口扩展性：预留删除接口，避免后续修改基类破坏派生类。
     */
    virtual void remove(const Key& key) {}

    /**
     * @brief 获取缓存当前大小
     * @return size_t 有效项数量（无符号整数，避免负数）
     * @高级语法解析：
     *  1. const成员函数：保证函数不会修改对象的成员变量，
     *     是C++「常量正确性」的核心，const对象只能调用const函数；
     *  2. size_t：标准无符号整数类型，适配不同平台的内存寻址（32/64位）。
     */
    virtual size_t size() const = 0;

    /**
     * @brief 获取缓存最大容量
     * @return size_t 缓存容量
     * @高级语法解析：
     *  const成员函数：容量是缓存的「不变属性」，读取时不应修改对象状态。
     */
    virtual size_t capacity() const = 0;

    /**
     * @brief 清空缓存（纯虚函数：强制实现）
     * @高级语法解析：
     *  纯虚函数：清空缓存是核心操作，所有策略必须实现，
     *  保证接口的完整性（比如释放内存、重置状态）。
     */
    virtual void clear() = 0;
};

} // namespace Jcache
