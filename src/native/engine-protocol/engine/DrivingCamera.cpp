// DrivingCamera.cpp

#include "engine/DrivingCamera.h"

#include "protocol/Protocol.h"
#include "engine/ObjContainerHooks.h"
#include "logging/Log.h"
#include "memory/CodePatcher.h"

#include <string>

namespace Engine
{
    namespace
    {
        // the camera's update takes the application in eax and the vehicle in ebx
        const CodePatcher::RegisterConvention UpdateCameraConvention{
            {CodePatcher::Register::Eax, CodePatcher::Register::Ebx}, 0};
    }

    bool DrivingCamera::SetVehicle(int objectId)
    {
        if (objectId < 0)
        {
            followedObjectId = -1;
            return true;
        }
        if (!ObjContainerHooks::IsVehicle(ObjContainerHooks::FindObject(objectId)))
        {
            Log::Write("camera: object {} is not a vehicle", objectId);
            return false;
        }
        if (std::string errorMessage;
            !CodePatcher::InstallCall(Protocol::Get().hooks.drivingCameraCall, UpdateCameraConvention,
                                      reinterpret_cast<const void*>(&UpdateCamera), originalUpdateCamera, errorMessage))
        {
            Log::Write("camera: cannot follow another vehicle: {}", errorMessage);
            return false;
        }
        followedObjectId = objectId;
        return true;
    }

    void __stdcall DrivingCamera::UpdateCamera(std::uintptr_t application, std::uintptr_t vehicle)
    {
        if (followedObjectId >= 0)
        {
            const std::uintptr_t followed = ObjContainerHooks::FindObject(followedObjectId);
            if (ObjContainerHooks::IsVehicle(followed))
            {
                vehicle = followed;
            }
            else
            {
                followedObjectId = -1;  // gone: the player's vehicle again
            }
        }
        reinterpret_cast<UpdateCameraFunction>(originalUpdateCamera)(application, vehicle);
    }
}
