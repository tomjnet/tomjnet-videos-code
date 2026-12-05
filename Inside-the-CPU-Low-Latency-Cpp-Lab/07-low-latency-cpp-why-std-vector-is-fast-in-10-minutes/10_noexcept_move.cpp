// Why std::vector Is So Fast: Data Structures for Low Latency C++ - slide 10: noexcept moves, or growth copies
// Build: make 10_noexcept_move
#include <cstddef>
#include <iostream>
#include <type_traits>
#include <vector>

static long copies = 0, moves = 0;                 // what the slide's Msg counts
static long copies_throwing = 0, moves_throwing = 0;

struct Msg {                             // counts what growth does
    Msg() = default;
    Msg(const Msg&) { ++copies; }        // a deep copy: slow
    Msg(Msg&&) noexcept { ++moves; }     // noexcept: vector may move
};

struct MsgThrowing {                     // the same type, but the move constructor is not noexcept
    MsgThrowing() = default;
    MsgThrowing(const MsgThrowing&) { ++copies_throwing; }
    MsgThrowing(MsgThrowing&&) { ++moves_throwing; }
};

int main() {
    std::vector<Msg> v(1000);
    v.reserve(v.capacity() + 1);             // force one reallocation
    // with noexcept:    1000 moves, 0 copies
    // without noexcept: 1000 copies, because std::move_if_noexcept
    // keeps the strong exception guarantee, and you pay for it

    std::vector<MsgThrowing> t(1000);
    t.reserve(t.capacity() + 1);             // the same reallocation

    std::cout << "one reallocation of 1000 elements\n";
    std::cout << "  Msg         (move is noexcept):     " << moves << " moves, " << copies << " copies\n";
    std::cout << "  MsgThrowing (move is not noexcept): " << moves_throwing << " moves, " << copies_throwing
              << " copies\n";
    std::cout << "is_nothrow_move_constructible: Msg " << std::is_nothrow_move_constructible_v<Msg> << ", MsgThrowing "
              << std::is_nothrow_move_constructible_v<MsgThrowing> << "\n";
    std::cout << "for a type that owns a string or a buffer, every copy is an allocation inside the slowest push\n";
    return (v.size() == 1000 && t.size() == 1000 && moves + copies == 1000 && moves_throwing + copies_throwing == 1000)
               ? 0 : 1;
}
