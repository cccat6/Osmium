#include "LiveLocalization.h"
#if __has_include("UI/Xaml/Control/LiveLocalization.g.cpp")
#include "UI/Xaml/Control/LiveLocalization.g.cpp"
#endif

import std;
import winrt.Microsoft.UI.Xaml.Markup;
import winrt.Microsoft.Windows.ApplicationModel.Resources;
import winrt.Microsoft.UI.Xaml.Automation;
import winrt.Windows.Foundation.Collections;

namespace winrt::Osmium::UI::Xaml::Control::implementation
{
    namespace
    {
        using namespace Microsoft::UI::Xaml;
        using namespace Microsoft::UI::Xaml::Markup;
        using namespace Microsoft::Windows::ApplicationModel::Resources;

        struct Entry final
        {
            weak_ref<DependencyObject> target;
            hstring key;
        };

        // XAML objects and language changes are owned by the UI thread.
        std::vector<Entry>& Entries()
        {
            static std::vector<Entry> entries;
            return entries;
        }

        bool& TrackingFailed()
        {
            static bool failed{};
            return failed;
        }

        IXamlMember FindMember(IXamlType type, hstring const& name)
        {
            while (type)
            {
                if (const IXamlMember member = type.GetMember(name)) return member;
                type = type.BaseType();
            }
            return nullptr;
        }
    }

    Microsoft::UI::Xaml::DependencyProperty LiveLocalization::KeyProperty()
    {
        using namespace Microsoft::UI::Xaml;
        static const DependencyProperty property = DependencyProperty::RegisterAttached(
            L"Key", xaml_typename<hstring>(), xaml_typename<class_type>(),
            PropertyMetadata{box_value(hstring{}), PropertyChangedCallback{&LiveLocalization::KeyChanged}});
        return property;
    }

    hstring LiveLocalization::GetKey(Microsoft::UI::Xaml::DependencyObject const& target)
    {
        return unbox_value_or<hstring>(target.GetValue(KeyProperty()), L"");
    }

    void LiveLocalization::SetKey(Microsoft::UI::Xaml::DependencyObject const& target, hstring const& value)
    {
        target.SetValue(KeyProperty(), box_value(value));
    }

    void LiveLocalization::KeyChanged(Microsoft::UI::Xaml::DependencyObject const& target,
        Microsoft::UI::Xaml::DependencyPropertyChangedEventArgs const& args)
    {
        try
        {
            const hstring key = unbox_value_or<hstring>(args.NewValue(), L"");
            const hstring previous = unbox_value_or<hstring>(args.OldValue(), L"");
            auto& entries = Entries();
            if (!previous.empty() || entries.size() % 128 == 0)
            {
                std::erase_if(entries, [&](Entry const& entry)
                {
                    const DependencyObject object = entry.target.get();
                    return !object || object == target;
                });
            }
            if (!key.empty()) entries.push_back({make_weak(target), key});
        }
        catch (hresult_error const& error)
        {
            TrackingFailed() = true;
            OutputDebugStringW((L"Could not track localized XAML: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
    }

    bool LiveLocalization::Refresh(hstring const& language)
    {
        using namespace Microsoft::UI::Xaml;
        using namespace Microsoft::UI::Xaml::Markup;
        using namespace Microsoft::Windows::ApplicationModel::Resources;

        const IXamlMetadataProvider provider = Application::Current().as<IXamlMetadataProvider>();
        const ResourceManager manager{ResourceLoader::GetDefaultResourceFilePath()};
        const ResourceMap resources = manager.MainResourceMap().GetSubtree(L"Resources");
        const ResourceContext context = manager.CreateResourceContext();
        context.QualifierValues().Insert(L"Language", language);

        constexpr std::array<std::wstring_view, 10> properties{
            L"Text", L"Content", L"Title", L"Header", L"Description", L"CloseButtonText",
            L"PrimaryButtonText", L"PlaceholderText", L"Message", L"Label"};
        auto& entries = Entries();
        std::erase_if(entries, [](Entry const& entry) { return !entry.target.get(); });
        // Setting a property can instantiate another template and register new elements.
        const std::vector<Entry> snapshot(entries);
        bool complete = !TrackingFailed();
        for (Entry const& entry : snapshot)
        {
            const DependencyObject target = entry.target.get();
            if (!target) continue;
            try
            {
                const IXamlType type = provider.GetXamlType(get_class_name(target));
                if (!type)
                {
                    complete = false;
                    OutputDebugStringW((L"Cannot localize XAML type " + std::wstring(get_class_name(target)) + L"\r\n").c_str());
                    continue;
                }
                bool applied = false;
                for (std::wstring_view property : properties)
                {
                    const hstring path{std::wstring(entry.key) + L"/" + std::wstring(property)};
                    const ResourceCandidate candidate = resources.TryGetValue(path, context);
                    if (!candidate) continue;
                    const IXamlMember member = FindMember(type, hstring(property));
                    if (!member)
                    {
                        complete = false;
                        OutputDebugStringW((L"Cannot localize XAML property " + std::wstring(path) + L"\r\n").c_str());
                        continue;
                    }
                    member.SetValue(target, box_value(candidate.ValueAsString()));
                    applied = true;
                }
                const hstring automationPath{std::wstring(entry.key) +
                    L"/[using:Microsoft.UI.Xaml.Automation]AutomationProperties/Name"};
                if (const ResourceCandidate name = resources.TryGetValue(automationPath, context))
                {
                    Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(target, name.ValueAsString());
                    applied = true;
                }
                if (!applied)
                {
                    complete = false;
                    OutputDebugStringW((L"No localized properties found for " + std::wstring(entry.key) + L"\r\n").c_str());
                }
            }
            catch (hresult_error const& error)
            {
                complete = false;
                OutputDebugStringW((L"Cannot localize " + std::wstring(entry.key) + L": " +
                    std::wstring(error.message()) + L"\r\n").c_str());
            }
        }
        return complete;
    }
}
