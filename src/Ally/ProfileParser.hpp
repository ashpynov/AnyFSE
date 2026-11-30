#pragma once

#include "Ally/Hid.hpp"
#include "Ally/Profile.hpp"

namespace Ally::ProfileParser
{
    // With OnlySticks, button bindings and CombKeys files are not required.
    bool Load(Profile::Mode mode, Hid::Mapping& mapping, bool OnlySticks = true);
}
