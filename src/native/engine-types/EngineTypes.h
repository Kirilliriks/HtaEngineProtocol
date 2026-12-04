// EngineTypes.h
//
// What the engine types share (the classes themselves, under truxx/..., mirror the game's own source tree and are
// written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files).
//
// A class of hta.exe is a struct of its known fields at their offsets, its function table's known methods, and its
// constants:
//
//     hta::Vehicle* vehicle = hta::Vehicle::At(address);
//     if (vehicle->playerControlled != 0) vehicle->throttle = 1.0f;
//     const float mass = vehicle->GetMass();
//
// The numbers are compiled in; EngineProtocol checks them against the running build's data file as it reads it
// (Protocol, EngineTypes::entries) and uses no file whose numbers differ. What differs between builds - where a
// function or a global variable lies in hta.exe - is never compiled in: a class's non-virtual functions and its globals
// take their addresses from the running build's data file (EngineTypes::addresses, filled by Protocol::SetCurrent),
// each by its name (EngineTypes::Address, EngineTypesAddresses.h).
// Only engine-protocol.dll has that table: an extension reaches the engine through the SDK. A struct is a view of an
// object of the game: valid while the object lives (see EngineMemory.h for when the game may delete one).

#pragma once

#include "EngineTypesAddresses.h"
#include <cstddef>
#include <cstdint>

namespace EngineTypes
{
    // One number the engine types were compiled with: [section] key of the data files.
    struct Entry
    {
        const char* section;
        const char* key;
        std::int64_t value;
    };

    extern const Entry entries[];
    extern const std::size_t entryCount;

    // A function ({ address, code }: its code is checked too) or a global variable (its address) of the data files,
    // whose address the running build's file gives. A function that takes arguments in registers names them (their x86
    // encoding, CodePatcher::Register) and its stack arguments: its address in the table is then CodePatcher's caller
    // of it, a __stdcall function with the register arguments first.
    struct AddressEntry
    {
        const char* section;
        const char* key;
        bool function;
        const std::uint8_t* registers = nullptr;
        std::uint8_t registerCount = 0;
        std::uint8_t stackArguments = 0;
    };

    extern const AddressEntry addressEntries[];
    extern const std::size_t addressCount;
    extern std::uintptr_t addresses[];  // by Address (the entries' order), the running build's

    // The function at the running build's address of an entry.
    template <typename Function>
    Function FunctionAt(Address address)
    {
        return reinterpret_cast<Function>(addresses[static_cast<std::size_t>(address)]);
    }

    // The global variable at the running build's address of an entry.
    template <typename Type>
    Type& GlobalAt(Address address)
    {
        return *reinterpret_cast<Type*>(addresses[static_cast<std::size_t>(address)]);
    }

    // The function at an offset of the object's function table.
    template <typename Function>
    Function Virtual(const void* object, std::uint32_t offset)
    {
        const std::uintptr_t table = *static_cast<const std::uintptr_t*>(object);
        return reinterpret_cast<Function>(*reinterpret_cast<const std::uintptr_t*>(table + offset));
    }
}

// The engine's std::map and std::set: a red-black tree with a head node, nil (its isNil byte set); the head's parent
// is the root, its left the first node in key order and its right the last. Each tree's node is an engine type of its
// own (hta::VehiclePartNode, ...: left, parent, right, the tree's values, isNil); these walk any of them. Every walk is
// bounded: a tree being changed by another thread, or memory that is no tree, ends it rather than looping.
namespace hta
{
    constexpr int MaximumTreeDepth = 64;  // a red-black tree of 2^32 nodes is less deep
    constexpr std::size_t MaximumParts = 64;  // a vehicle's parts or a compound gun's members walked at most

    template <typename Node>
    bool IsNil(const Node* node)
    {
        return node == nullptr || node->isNil != 0;
    }

    // The node after this one in key order, as the engine's own iterator steps: the first of its right subtree, else
    // the first ancestor it lies left of; the head after the last node (null: the tree could not be followed).
    template <typename Node>
    Node* NextNode(Node* node)
    {
        if (!IsNil(node->right))
        {
            node = node->right;
            for (int depth = 0; !IsNil(node->left); ++depth)
            {
                if (depth == MaximumTreeDepth)
                {
                    return nullptr;
                }
                node = node->left;
            }
            return node;
        }
        Node* parent = node->parent;
        for (int depth = 0; !IsNil(parent) && node == parent->right; ++depth)
        {
            if (depth == MaximumTreeDepth)
            {
                return nullptr;
            }
            node = parent;
            parent = parent->parent;
        }
        return parent;
    }

    // Calls visit(node) for at most maximum nodes of the tree whose head is given (null: none), in key order. The
    // order is the same in every game for the same keys; the tree's shape is not (it follows the order the keys went
    // in), so the nodes are numbered by this walk, never by the tree's shape.
    template <typename Node, typename Visit>
    void ForEachNode(Node* head, std::size_t maximum, Visit&& visit)
    {
        if (head == nullptr)
        {
            return;
        }
        std::size_t count = 0;
        for (Node* node = head->left; !IsNil(node) && count < maximum; node = NextNode(node), ++count)
        {
            visit(*node);
        }
    }

    // Calls visit(address) with each non-null object of a tree whose nodes hold an object pointer (object), in key
    // order, at most maximum of them.
    template <typename Node, typename Visit>
    void ForEachObject(Node* head, std::size_t maximum, Visit&& visit)
    {
        ForEachNode(head, maximum, [&](Node& node) {
            if (node.object != nullptr)
            {
                visit(reinterpret_cast<std::uintptr_t>(node.object));
            }
        });
    }

    // The first node in key order that matches (null: none among the first maximum nodes).
    template <typename Node, typename Match>
    Node* FindNodeIf(Node* head, std::size_t maximum, Match&& match)
    {
        Node* found = nullptr;
        ForEachNode(head, maximum, [&](Node& node) {
            if (found == nullptr && match(node))
            {
                found = &node;
            }
        });
        return found;
    }

    // The node of a key, searched from the root as the tree's own find does (null: none). compare(node): negative when
    // the key is before the node's key, positive when after, zero when it is the node's.
    template <typename Node, typename Compare>
    Node* FindNode(Node* head, Compare&& compare)
    {
        if (head == nullptr)
        {
            return nullptr;
        }
        Node* node = head->parent;  // the root
        for (int depth = 0; !IsNil(node) && depth <= MaximumTreeDepth; ++depth)
        {
            const int order = compare(*node);
            if (order == 0)
            {
                return node;
            }
            node = order < 0 ? node->left : node->right;
        }
        return nullptr;
    }
}
