#pragma once

#include <atomic>

namespace diligence
{

/**
    Ce que fait le fil de l'interface en ce moment (texte UTF-8 littéral), pour le détecteur de blocages :
    si l'interface ne répond plus, le journal dit pendant quoi.
        Activity::Scope a ("ouverture VBMatrix In 3");
*/
namespace Activity
{
    inline std::atomic<const char*>& current()
    {
        static std::atomic<const char*> what { nullptr };
        return what;
    }

    struct Scope
    {
        explicit Scope (const char* what) : previous (current().exchange (what)) {}
        ~Scope() { current().store (previous); }
        const char* previous;
    };
}

} // namespace diligence
