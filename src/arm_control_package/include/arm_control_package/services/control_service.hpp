#pragma once

namespace arm_control_package
{
    class ControlService
    {
    public:
        virtual ~ControlService() = default;
        virtual void start() = 0;
        virtual void stop() = 0;
    };
} // namespace arm_control_package
