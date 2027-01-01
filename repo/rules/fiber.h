// A function that can stop in the middle and go on later, on its own stack.
#pragma once
#include <memory>
#ifdef _WIN32
#include <windows.h>
#elif defined(__x86_64__) && defined(__GNUC__)
#define FIBER_OWN_SWITCH                      // swapcontext asks the operating system for something at each switch, which costs more than all the rest
#include <cstdint>
#else
#include <ucontext.h>
#endif

namespace live {
class Fiber {
public:
    using Body = void (*)(void *);
    Fiber() = default;
    Fiber(const Fiber &) = delete;
    Fiber &operator=(const Fiber &) = delete;
    ~Fiber() { forget(); }

    // Sets the function up; an earlier one that has not finished is simply left where it is.
    void start(Body body, void *argument) {
        if (!finished_) forget();
        body_ = body;
        argument_ = argument;
        finished_ = false;
    }
    // Runs until the function pauses or ends; true: it has ended.
    bool resume() {
        Fiber *const before = current_;
        if (!ready_) make();
        current_ = this;
#ifdef _WIN32
        if (!IsThreadAFiber()) ConvertThreadToFiber(nullptr);
        caller_ = GetCurrentFiber();
        SwitchToFiber(own_);
#elif defined(FIBER_OWN_SWITCH)
        change(&caller_, own_);
#else
        swapcontext(&caller_, &own_);
#endif
        current_ = before;
        return finished_;
    }
    // Called by the function itself: back to where resume() was called.
    static void pause() { current_->leave(); }

private:
    static constexpr std::size_t StackSize = 256 * 1024;
    Body body_ = nullptr;
    void *argument_ = nullptr;
    bool finished_ = true, ready_ = false;
    static inline Fiber *current_ = nullptr;

    void loop() {
        for (;;) {                            // the same stack serves one function after the other
            body_(argument_);
            finished_ = true;
            leave();
        }
    }
#ifdef _WIN32
    void *own_ = nullptr, *caller_ = nullptr;
    static void CALLBACK enter(void *self) { static_cast<Fiber *>(self)->loop(); }
    void make() { own_ = CreateFiberEx(0, StackSize, 0, enter, this); ready_ = true; }
    void forget() { if (own_) DeleteFiber(own_); own_ = nullptr; ready_ = false; }
    void leave() { SwitchToFiber(caller_); }
#elif defined(FIBER_OWN_SWITCH)
    void *own_ = nullptr, *caller_ = nullptr;     // the stack pointers of the two sides
    std::unique_ptr<char[]> stack_;
    // Puts away what a function has to preserve, changes the stack and takes the same from there.
    __attribute__((naked, noinline)) static void change(void **, void *) {
        __asm__("push %rbp\n push %rbx\n push %r12\n push %r13\n push %r14\n push %r15\n"
                "sub $8, %rsp\n stmxcsr (%rsp)\n fnstcw 4(%rsp)\n"
                "mov %rsp, (%rdi)\n mov %rsi, %rsp\n"
                "ldmxcsr (%rsp)\n fldcw 4(%rsp)\n add $8, %rsp\n"
                "pop %r15\n pop %r14\n pop %r13\n pop %r12\n pop %rbx\n pop %rbp\n ret");
    }
    static void enter() { current_->loop(); }
    void make() {
        if (!stack_) stack_.reset(new char[StackSize]);
        const std::uintptr_t top = (reinterpret_cast<std::uintptr_t>(stack_.get()) + StackSize) & ~std::uintptr_t(15);
        auto *const at = reinterpret_cast<std::uint64_t *>(top) - 11;      // a function begins 8 beside a multiple of 16
        for (int i = 0; i < 11; i++) at[i] = 0;
        at[0] = 0x1F80 | std::uint64_t(0x037F) << 32; // the usual settings for fractions
        at[7] = reinterpret_cast<std::uintptr_t>(&enter); // where the first switch returns to
        own_ = at;
        ready_ = true;
    }
    void forget() { ready_ = false; }
    void leave() { change(&own_, caller_); }
#else
    ucontext_t own_, caller_;
    std::unique_ptr<char[]> stack_;
    static void enter() { current_->loop(); }
    void make() {
        if (!stack_) stack_.reset(new char[StackSize]);
        getcontext(&own_);
        own_.uc_stack.ss_sp = stack_.get();
        own_.uc_stack.ss_size = StackSize;
        own_.uc_link = nullptr;
        makecontext(&own_, enter, 0);
        ready_ = true;
    }
    void forget() { ready_ = false; }
    void leave() { swapcontext(&own_, &caller_); }
#endif
};
}
