#pragma once

#include "FolderTemplates.g.h"

namespace winrt::Skerry::implementation
{

// Exists only because {x:Bind} needs a class.
struct FolderTemplates : FolderTemplatesT<FolderTemplates>
{
};

} // namespace winrt::Skerry::implementation

namespace winrt::Skerry::factory_implementation
{

struct FolderTemplates : FolderTemplatesT<FolderTemplates, implementation::FolderTemplates>
{
};

} // namespace winrt::Skerry::factory_implementation
