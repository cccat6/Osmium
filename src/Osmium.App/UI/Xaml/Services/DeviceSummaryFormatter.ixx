export module Osmium.UI.Xaml.Services.DeviceSummaryFormatter;

import std;
import Osmium.Core.Engine;

export namespace Osmium::UI::Xaml::Services
{
    std::wstring FormatDeviceSummary(Osmium::Core::Engine::DeviceInventory const& inventory);
}
