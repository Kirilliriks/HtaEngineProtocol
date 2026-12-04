// CodeMatcher.h
//
// Finds where the functions and global variables of one build of a module (hta.exe, or a DLL of
// the game: the source) are in another build (the target). Two builds made from almost the same
// source code keep most functions as they are, only moved: their calls, their jumps and the
// absolute addresses in them (globals, strings, function tables) point elsewhere. So two
// functions are compared instruction by instruction with those address fields left out, and each
// pair of address fields (source value -> target value) is a vote for where that address went.
//  - Run: each given function is searched in the target by its bytes outside the address
//    fields; a single place where the whole function compares equal is its place. The functions
//    a found one calls are found with it (the call's target in the target build), compared and
//    followed in turn, and so are the functions in a function table its code names (the table's
//    entries side by side). A function still not found takes the votes for its address, or the
//    shift of its nearest found neighbours (the linker keeps one source file's functions
//    together, in their order) when its code there starts the same, or the one place whose
//    instructions are the same but for their numbers (an assertion's source line, a constant).
//  - Every function a whole comparison found equal is Exact. Changed: its place is certain (a
//    call or a vote names it) but its code differs, the build changed it. Probable: placed by its
//    neighbours, its first instructions equal. The last two need a person to check them.
//  - Every other address is settled by what the target holds: code inside an Exact function keeps
//    its distance from the function's start, other code is where the same instructions are (at its
//    neighbours' shift, else the one such place). Data the matched code never names: where its
//    content is (a string by its characters, a table by its words, the addresses among them as
//    where they went), else what the target's copies of the instructions that hold its address
//    hold. Only an address placed near a referenced one whose content there tells nothing stays
//    a guess (Probable).
//  - In the instructions of every function compared that differs, a displacement or immediate
//    that changed while the instruction stayed the same kind (a structure's field moved, a
//    constant changed) is kept as a number change.

#pragma once

#include "ExecutableImage.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

class CodeMatcher
{
public:
    enum class Confidence
    {
        Exact,
        Changed,
        Probable,
    };

    struct Match
    {
        std::uint32_t address = 0;
        Confidence confidence = Confidence::Exact;
        std::string note;  // why it is not Exact, or a disagreement of the votes
    };

    CodeMatcher(const ExecutableImage& source, const ExecutableImage& target) : source(source), target(target) {}

    // Finds the given source functions (and what they call) in the target.
    void Run(const std::vector<std::uint32_t>& functions);

    std::optional<Match> FindFunction(std::uint32_t address) const;
    // Any source address: a function, an instruction, a global variable, a string, a table; one
    // found no other way is placed by the nearest one the matched code references (Probable).
    std::optional<Match> FindAddress(std::uint32_t address) const;
    // The numbers (displacements, immediates) the target's instructions have where the source's
    // have value, in the functions compared that differ (with how often each was seen).
    std::map<std::uint32_t, int> GetNumberChanges(std::uint32_t value) const;
    // The functions compared on the way (the given ones and every one reached from them), and how
    // many of them are equal: how much of the module the two builds share.
    std::size_t GetComparedCount() const { return compared; }
    std::size_t GetEqualCount() const { return equal; }
    std::size_t GetSameShapeCount() const { return sameShape; }  // not equal: only numbers differ
    // The operands of the source function's instructions that hold value (an immediate equal to
    // it or to -value, or a displacement equal to it that is no stack slot: not based on esp /
    // ebp, which a structure's field never is), read from the same instructions of the
    // function's match, one per use (a -value use read back as its negation). Nothing (problem:
    // why) when the function is not found, none of its instructions holds the value, or the
    // functions do not line up before a use.
    std::optional<std::vector<std::uint32_t>> ReadOperands(std::uint32_t function, std::uint32_t value,
                                                           std::string& problem) const;

    // The length of the whole instructions at address that cover at least minimumLength bytes,
    // 0 when they cannot be decoded; hasRelative: one of them is a relative jump or call.
    static std::size_t CoverInstructions(const ExecutableImage& image, std::uint32_t address,
                                         std::size_t minimumLength, bool& hasRelative);

private:
    struct Reference
    {
        std::uint32_t source = 0;
        std::uint32_t target = 0;
        bool call = false;
    };
    struct Comparison
    {
        std::size_t sourceLength = 0;  // instructions of the source function
        std::size_t equalPrefix = 0;   // its first instructions the target's equal (address fields aside)
        bool exact = false;            // all of them, and the target's function ends where it does
        // every instruction of both the same kind and length: only their numbers differ (a source
        // line in an assertion, a constant, a field's offset)
        bool sameShape = false;
        std::vector<Reference> references;  // the address fields of the equal prefix
        std::vector<std::pair<std::uint32_t, std::uint32_t>> numberChanges;  // source -> target value
    };

    Comparison Compare(std::uint32_t sourceAddress, std::uint32_t targetAddress) const;
    // shapeOnly: the immediates and displacements left out too (only the instructions' kinds count)
    std::vector<std::uint32_t> Search(std::uint32_t sourceAddress, bool shapeOnly = false) const;
    void Accept(std::uint32_t sourceAddress, std::uint32_t targetAddress, Confidence confidence, std::string note,
                const Comparison& comparison);
    void WalkTable(std::uint32_t sourceAddress, std::uint32_t targetAddress);
    void FollowPending(const std::set<std::uint32_t>& wanted);
    bool Place(std::uint32_t sourceAddress);
    std::optional<std::pair<std::uint32_t, Comparison>> CompareAtNeighbourShift(std::uint32_t sourceAddress) const;
    static bool IsProbable(const Comparison& comparison);
    std::optional<std::uint32_t> GetTopVote(std::uint32_t sourceAddress, std::string& note) const;
    std::optional<std::uint32_t> GetKnownAddress(std::uint32_t sourceAddress) const;
    struct ContentPattern
    {
        std::vector<std::uint8_t> bytes;
        std::vector<bool> fixed;   // false: any byte
        bool wholeString = false;  // the source's string starts after a zero: so must the target's
    };
    ContentPattern GetContentPattern(std::uint32_t address) const;
    bool ContentMatches(const ContentPattern& content, std::uint32_t targetAddress) const;
    std::optional<Match> FindByContent(std::uint32_t address) const;
    std::optional<Match> FindCode(std::uint32_t address) const;
    std::optional<Match> FindByReference(std::uint32_t address) const;

    const ExecutableImage& source;
    const ExecutableImage& target;
    std::map<std::uint32_t, Match> functions;                       // source -> target
    std::map<std::uint32_t, std::map<std::uint32_t, int>> votes;    // source address -> target address -> count
    std::map<std::uint32_t, std::map<std::uint32_t, int>> numberChanges;
    struct Pending
    {
        std::uint32_t source = 0;
        std::uint32_t target = 0;
        // an entry of a table: maybe no function (a switch's jump table holds places inside one)
        bool fromTable = false;
    };
    std::deque<Pending> pending;  // functions found, not compared yet
    std::set<std::uint32_t> walkedTables;
    std::set<std::uint32_t> countedOnly;  // compared and differing, not followed: counted once
    std::size_t compared = 0;
    std::size_t equal = 0;
    std::size_t sameShape = 0;
    void Count(const Comparison& comparison);
};
