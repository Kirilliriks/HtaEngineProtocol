// EngineTool.h
//
// An optional feature an extension switches on with Register (see EngineExtension), such as
// GameWindowCursor, FramePacing or ImGuiProvider. A tool is a listener with a name; one
// extension at a time may own a tool of a name (EngineProtocol keeps that registry), so two
// extensions never both confine the cursor or both draw an overlay.
//
// To change what a tool does, derive from it and override its virtual methods (e.g.
// ImGuiProvider::DrawContent), then Register the subclass instead.

#pragma once

#include "listeners/EngineListener.h"

#include <string>
#include <utility>

class EngineTool : public EngineListener
{
public:
    explicit EngineTool(std::string name) : name(std::move(name)) {}

    const std::string& GetName() const { return name; }

    // Registers its listeners and sets itself up. False (and why) when it cannot run.
    virtual bool Start(std::string& errorMessage) = 0;

    // Undoes what Start did. Also called after a failed Start.
    virtual void Stop() { UnregisterListeners(); }

private:
    std::string name;
};
