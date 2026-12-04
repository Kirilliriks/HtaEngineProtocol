// truxx/Server/Objects/ArticleNode.h
//
// The game's ArticleNode (its source file not named in hta.exe: placed by its family (?)).
// Its own known fields at their offsets, the unknown bytes between them padding.
// A view of an object of the game: never constructed, copied or deleted here.
//
// Written by src/engine-types/generate_engine_types.py from schema.toml and the engine data files; do not edit.

#pragma once

#include "EngineTypes.h"

#include <cstddef>
#include <cstdint>

namespace hta
{
#pragma pack(push, 1)
    struct ArticleNode
    {
        ArticleNode* left;  // 0x0 tree.node-left (ArticleNode): the head's: the first node
        ArticleNode* parent;  // 0x4 tree.node-parent (ArticleNode): the head's: the root
        ArticleNode* right;  // 0x8 tree.node-right (ArticleNode): the head's: the last node
        std::byte unknownC[0x4];
        std::byte article;  // 0x10 workshop.articles-node-article (ArticleNode): the Article, by value
        std::byte unknown11[0x44];
        std::uint8_t isNil;  // 0x55 workshop.articles-node-is-nil (ArticleNode): nonzero: the head (the end)

        ArticleNode() = delete;
        ArticleNode(const ArticleNode&) = delete;
        ArticleNode& operator=(const ArticleNode&) = delete;

        static ArticleNode* At(std::uintptr_t address) { return reinterpret_cast<ArticleNode*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(ArticleNode, left) == 0x0);
    static_assert(offsetof(ArticleNode, parent) == 0x4);
    static_assert(offsetof(ArticleNode, right) == 0x8);
    static_assert(offsetof(ArticleNode, article) == 0x10);
    static_assert(offsetof(ArticleNode, isNil) == 0x55);
}
