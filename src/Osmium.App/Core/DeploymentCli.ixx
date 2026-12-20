export module Osmium.Core.DeploymentCli;

import std;

export namespace Osmium::Core
{
    int RunDeploymentCli(std::span<wchar_t* const> arguments);
}
