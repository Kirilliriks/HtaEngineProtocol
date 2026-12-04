// truxx/Server/Objects/Article.h
//
// The game's Article (hta.exe: truxx\Server\Objects\Article.cpp).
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
    struct Article
    {
        std::int32_t prototypeId;  // 0x0 article.prototype-id (Article)
        std::byte unknown4[0xC];
        std::uint32_t basePrice;  // 0x10 article.base-price (Article)
        float dispersion;  // 0x14 article.dispersion (Article): percent
        float externalCoefficient;  // 0x18 article.external-coefficient (Article)
        float randomCoefficient;  // 0x1C article.random-coefficient (Article)
        float dispersionFactor;  // 0x20 article.dispersion-factor (Article): rolled from dispersion, not saved
        std::uint8_t exported;  // 0x24 article.exported (Article): the town sells it
        std::uint8_t imported;  // 0x25 article.imported (Article): the town buys it at the full price
        std::byte unknown26[0x2];
        std::int32_t amount;  // 0x28 article.amount (Article): in stock
        std::int32_t maxCount;  // 0x2C article.max-count (Article)
        std::int32_t minCount;  // 0x30 article.min-count (Article)
        std::int32_t amountDynamic;  // 0x34 article.amount-dynamic (Article): 1: the stock regenerates
        std::int32_t priceDynamic;  // 0x38 article.price-dynamic (Article): 1: the price follows the stock
        float regenerationPeriod;  // 0x3C article.regeneration-period (Article): seconds
        float afterLastRegeneration;  // 0x40 article.after-last-regeneration (Article): seconds

        Article() = delete;
        Article(const Article&) = delete;
        Article& operator=(const Article&) = delete;

        static Article* At(std::uintptr_t address) { return reinterpret_cast<Article*>(address); }
        std::uintptr_t Address() const { return reinterpret_cast<std::uintptr_t>(this); }

        // article.buy-price (Article), at the running build's address: what the player pays
        std::int32_t GetBuyPrice() { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Article*)>(EngineTypes::Address::Article_GetBuyPrice)(this); }
        // article.sell-price (Article), at the running build's address: what the player gets
        std::int32_t GetSellPrice() { return EngineTypes::FunctionAt<std::int32_t(__thiscall*)(Article*)>(EngineTypes::Address::Article_GetSellPrice)(this); }
    };
#pragma pack(pop)

    static_assert(offsetof(Article, prototypeId) == 0x0);
    static_assert(offsetof(Article, basePrice) == 0x10);
    static_assert(offsetof(Article, dispersion) == 0x14);
    static_assert(offsetof(Article, externalCoefficient) == 0x18);
    static_assert(offsetof(Article, randomCoefficient) == 0x1C);
    static_assert(offsetof(Article, dispersionFactor) == 0x20);
    static_assert(offsetof(Article, exported) == 0x24);
    static_assert(offsetof(Article, imported) == 0x25);
    static_assert(offsetof(Article, amount) == 0x28);
    static_assert(offsetof(Article, maxCount) == 0x2C);
    static_assert(offsetof(Article, minCount) == 0x30);
    static_assert(offsetof(Article, amountDynamic) == 0x34);
    static_assert(offsetof(Article, priceDynamic) == 0x38);
    static_assert(offsetof(Article, regenerationPeriod) == 0x3C);
    static_assert(offsetof(Article, afterLastRegeneration) == 0x40);
}
