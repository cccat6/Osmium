export module Osmium.Core.StartupDiagnostics;

import std;

export namespace Osmium::Core
{
    void ReportStartupFailure(std::wstring_view detail, bool showDialog) noexcept;
}
