#pragma once

#include "DriveTemplates.g.h"

namespace winrt::Skerry::implementation
{

// Exists only because {x:Bind} needs a class.
struct DriveTemplates : DriveTemplatesT<DriveTemplates>
{
};

} // namespace winrt::Skerry::implementation

namespace winrt::Skerry::factory_implementation
{

struct DriveTemplates : DriveTemplatesT<DriveTemplates, implementation::DriveTemplates>
{
};

} // namespace winrt::Skerry::factory_implementation
