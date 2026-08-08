/**
 * ===========================================================================
 * C++ 右值引用、移动语义、完美转发 —— 完整演示
 * ===========================================================================
 *
 * 编译: g++ -std=c++17 -O2 -o build/move_demo move_semantics_demo.cpp
 * 运行: ./build/move_demo
 *
 * 三大核心概念:
 *   1. 右值引用 (T&&)      — 绑定到临时对象/即将销毁的对象
 *   2. 移动语义 (std::move) — 把资源从旧对象"窃取"到新对象，避免深拷贝
 *   3. 完美转发 (std::forward) — 把实参的值类别原封不动地传递给下一层函数
 */

#include <chrono>
#include <cstring>
#include <iostream>
#include <utility> // std::move, std::forward
#include <vector>

// =============================================
//  辅助: 带缩进的打印
// =============================================
static int g_indent = 0;
struct Indent {
  Indent() { g_indent += 2; }
  ~Indent() { g_indent -= 2; }
};
#define LOG(msg) std::cout << std::string(g_indent, ' ') << msg << "\n"

// =============================================
//  1. 左值 vs 右值 —— 最基本的概念
// =============================================
void explain_lvalue_rvalue() {
  LOG("=== 1. 左值 (lvalue) vs 右值 (rvalue) ===");

  int a = 10;  // a 是左值: 有名字、有地址、可以取 &
  int *p = &a; // ✅ OK

  // int* q = &(a + 5);  // ❌ 编译错误: a+5 是右值(临时结果), 没地址
  // int& r = 10;        // ❌ 编译错误: 左值引用不能绑到右值

  const int &cr = 10; // ✅ const 左值引用可以绑到右值 (历史原因)
  int &&rr = 10;      // ✅ 右值引用绑到右值 ← 这就是 T&&
  int &&rr2 = a + 5;  // ✅ 右值引用绑到临时表达式

  LOG("a   = " << a);
  LOG("&a  = " << p);
  LOG("rr  = " << rr << "  (右值引用绑定到字面量 10)");
  LOG("rr2 = " << rr2 << "  (右值引用绑定到临时表达式 a+5)");
  LOG("\"能取地址的是左值, 不能取地址的是右值\"");
}

// =============================================
//  2. 一个管理堆内存的类 —— 展示拷贝 vs 移动
// =============================================
class Buffer {
private:
  char *data_;
  size_t size_;

public:
  // 构造
  explicit Buffer(size_t size) : size_(size) {
    data_ = new char[size];
    LOG("[Buffer] 构造: 分配 " << size << " 字节 @ " << (void *)data_);
  }

  // 拷贝构造 (深拷贝 —— 昂贵!)
  Buffer(const Buffer &other) : size_(other.size_) {
    data_ = new char[size_];
    std::memcpy(data_, other.data_, size_);
    LOG("[Buffer] 拷贝构造: 深拷贝 " << size_ << " 字节  ← 慢!");
  }

  // 移动构造 (窃取资源 —— 便宜!)
  Buffer(Buffer &&other) noexcept : data_(other.data_), size_(other.size_) {
    // 把原对象掏空, 防止析构时 double-free
    other.data_ = nullptr;
    other.size_ = 0;
    LOG("[Buffer] 移动构造: 窃取指针  ← 快! O(1)");
  }

  // 拷贝赋值
  Buffer &operator=(const Buffer &other) {
    if (this != &other) {
      delete[] data_;
      size_ = other.size_;
      data_ = new char[size_];
      std::memcpy(data_, other.data_, size_);
      LOG("[Buffer] 拷贝赋值: 深拷贝 " << size_ << " 字节  ← 慢!");
    }
    return *this;
  }

  // 移动赋值
  Buffer &operator=(Buffer &&other) noexcept {
    if (this != &other) {
      delete[] data_;
      data_ = other.data_;
      size_ = other.size_;
      other.data_ = nullptr;
      other.size_ = 0;
      LOG("[Buffer] 移动赋值: 窃取指针  ← 快! O(1)");
    }
    return *this;
  }

  ~Buffer() {
    LOG("[Buffer] 析构 @ " << (void *)data_
                           << (data_ ? " (释放内存)" : " (已为空,无需释放)"));
    delete[] data_;
  }

  size_t size() const { return size_; }
};

// =============================================
//  3. 移动语义实战
// =============================================
void demo_move_semantics() {
  LOG("\n=== 2. 移动语义 (Move Semantics) ===");

  {
    Indent _;
    LOG("--- 场景 A: std::move 显式移动 ---");
    Indent _a;
    Buffer buf1(1024);            // 构造
    Buffer buf2(std::move(buf1)); // 移动构造! buf1 被掏空
    LOG("buf1.size() = " << buf1.size() << " (已被移走)");
    LOG("buf2.size() = " << buf2.size() << " (拥有资源)");
  }

  {
    Indent _;
    LOG("--- 场景 B: 临时对象自动触发移动 ---");
    Indent _b;
    std::vector<Buffer> vec;
    vec.push_back(Buffer(512)); // 临时对象 → 移动进 vector
    LOG("push_back 临时对象: 走的是移动构造!");
  }

  {
    Indent _;
    LOG("--- 场景 C: std::vector 扩容时移动 ---");
    Indent _c;
    std::vector<Buffer> vec2;
    vec2.emplace_back(128);
    LOG("--- 添加第二个元素, 触发扩容 ---");
    vec2.emplace_back(256);
    // 扩容时旧元素被移动而非拷贝 (因为 Buffer 有 noexcept 移动构造)
    LOG("扩容时老元素用了移动, 而非拷贝!");
  }

  {
    Indent _;
    LOG("--- 场景 D: 没有移动语义的世界 ---");
    Indent _d;
    LOG("每次传参/返回都要深拷贝, 性能灾难!");
    LOG("std::move 告诉编译器: 这个变量我不再需要了, 放心偷!");
  }
}

// =============================================
//  4. 完美转发 (Perfect Forwarding)
//     std::forward<T> 保持实参的值类别
// =============================================

// 三个重载: 接收左值 / const左值 / 右值
void sink(int &x) { LOG("[sink] int&  (左值引用)"); }
void sink(const int &x) { LOG("[sink] const int& (const左值引用)"); }
void sink(int &&x) { LOG("[sink] int&& (右值引用)"); }

// ❌ 不好的写法: 只用 T&& 但不 forward
template <typename T> void bad_forward(T &&arg) {
  // 右值引用变量本身：有名字、有地址、可以取 &、可以出现在赋值号左边, 是左值
  LOG("[bad_forward] 直接传: arg 是左值(有名字), 永远调 sink(int&)");
  sink(arg); // arg 有名字 → 左值 → 永远调 int& 版本
}

// std::forward的原理

// int x = 42;
// perfect_forward(x);
// T 被推导为 int&
// T&& arg → int& && arg → int& arg    (引用折叠)

// perfect_forward(10);
// T 被推导为 int
// T&& arg → int&& arg

// template<typename T>
// T&& forward(std::remove_reference_t<T>& arg) noexcept {
//     return static_cast<T&&>(arg);
// }

// ✅ 正确写法: 用 std::forward<T> 完美转发
template <typename T> void perfect_forward(T &&arg) {
  LOG("[perfect_forward] std::forward<T>: 原样保留值类别");
  sink(std::forward<T>(arg)); // 左值→左值, 右值→右值
}

// 可变参数 + 完美转发
template <typename... Args> void factory(const char *name, Args &&...args) {
  LOG("[factory] 创建 " << name << ", 完美转发 " << sizeof...(args)
                        << " 个参数");
  // 实际项目中这里会调用 make_unique / emplace_back 等
  // 这里只是演示, 所以展开后调用 sink
  (sink(std::forward<Args>(args)), ...); // C++17 折叠表达式
}

void demo_perfect_forwarding() {
  LOG("\n=== 3. 完美转发 (Perfect Forwarding) ===");

  int x = 42;

  {
    Indent _;
    LOG("--- 不好的转发 ---");
    {
      Indent _b;
      bad_forward(x);  // 期望 int&    实际 int&   ✔ 碰巧对了
      bad_forward(10); // 期望 int&&   实际 int&   ✘ 错了!
    }
  }

  {
    Indent _;
    LOG("--- 完美转发 ---");
    {
      Indent _p;
      perfect_forward(x);            // int&    → sink(int&)   ✔
      perfect_forward(10);           // int&&   → sink(int&&)  ✔
      perfect_forward(std::move(x)); // int&& → sink(int&&)  ✔
    }
  }

  {
    Indent _;
    LOG("--- 可变参数 + 完美转发 ---");
    {
      Indent _v;
      int a = 1;
      factory("Widget", a, 2, std::move(a));
    }
  }
}

// =============================================
//  5. 引用折叠规则 (理解 std::forward 的前提)
// =============================================
void demo_reference_collapsing() {
  LOG("\n=== 4. 引用折叠规则 ===");
  LOG("T&  &   → T&");
  LOG("T&  &&  → T&");
  LOG("T&& &   → T&");
  LOG("T&& &&  → T&&   ← 唯一得到右值引用的情况");
  LOG("");
  LOG("template<typename T> void f(T&& arg)");
  LOG("  传左值: T = int&  → T&& = int& && = int&  (左值引用)");
  LOG("  传右值: T = int   → T&& = int&&    = int&& (右值引用)");
  LOG("这就是 \"万能引用/转发引用\"!");
}

// =============================================
//  6. 实际性能对比
// =============================================
class BigData {
  std::vector<int> data_;

public:
  explicit BigData(size_t n) : data_(n) {
    for (size_t i = 0; i < n; ++i)
      data_[i] = static_cast<int>(i);
  }
  BigData(const BigData &) = default;     // 拷贝: O(n)
  BigData(BigData &&) noexcept = default; // 移动: O(1)
};

BigData make_big() { return BigData(10'000'000); }

void demo_performance() {
  LOG("\n=== 5. 性能对比 ===");

  const int N = 100;

  // 拷贝版本
  auto t1 = std::chrono::steady_clock::now();
  for (int i = 0; i < N; ++i) {
    BigData src(10'000'000);
    BigData dst = src; // 拷贝
  }
  auto t2 = std::chrono::steady_clock::now();

  // 移动版本
  auto t3 = std::chrono::steady_clock::now();
  for (int i = 0; i < N; ++i) {
    BigData src(10'000'000);
    BigData dst = std::move(src); // 移动
  }
  auto t4 = std::chrono::steady_clock::now();

  auto copy_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(t2 - t1).count();
  auto move_ms =
      std::chrono::duration_cast<std::chrono::milliseconds>(t4 - t3).count();

  LOG("拷贝 " << N << " 次 × 10M int: " << copy_ms << " ms");
  LOG("移动 " << N << " 次 × 10M int: " << move_ms << " ms");
  LOG("加速比: " << (copy_ms > 0 ? (double)copy_ms / move_ms : 0) << "x");
}

// =============================================
//  主函数
// =============================================
int main() {
  std::cout << "\n"
            << "╔══════════════════════════════════════════════╗\n"
            << "║  C++ 右值引用 · 移动语义 · 完美转发 详解    ║\n"
            << "╚══════════════════════════════════════════════╝\n";

  explain_lvalue_rvalue();
  demo_move_semantics();
  demo_perfect_forwarding();
  demo_reference_collapsing();
  demo_performance();

  LOG("\n=== 总结 ===");
  LOG("1. 右值引用 T&&   → 绑定临时对象, 标记\"可以偷\"");
  LOG("2. 移动语义        → std::move 把资源所有权转移, 避免深拷贝");
  LOG("3. 完美转发        → std::forward<T> 保持参数的值类别");
  LOG("4. 万能引用        → T&& 在模板里既接受左值也接受右值");
  LOG("5. 引用折叠        → 左值引用\"传染\", 只有纯右值得 T&&");
  LOG("");
  LOG("口诀:");
  LOG("  std::move  = \"我要扔了, 你拿走吧\" (无条件转右值)");
  LOG("  std::forward = \"原来是什么, 就是什么\" (有条件保持)");

  return 0;
}
