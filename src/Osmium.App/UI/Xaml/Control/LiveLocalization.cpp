#include "XamlWorkaround.h"
#include "LiveLocalization.h"
#if __has_include("UI/Xaml/Control/LiveLocalization.g.cpp")
#include "UI/Xaml/Control/LiveLocalization.g.cpp"
#endif

import winrt.Microsoft.UI.Xaml.Markup;
import winrt.Microsoft.Windows.ApplicationModel.Resources;
import winrt.Microsoft.UI.Xaml.Automation;
import winrt.Microsoft.UI.Dispatching;
import Osmium.Core.LocalizationService;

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
            bool pending{};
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

        hstring& ActiveLanguage()
        {
            static hstring language;
            return language;
        }

        bool& RefreshQueued()
        {
            static bool queued{};
            return queued;
        }

        bool ApplyEntries(hstring const& language, bool pendingOnly);

        void QueuePendingLocalization()
        {
            if (RefreshQueued()) return;
            const Microsoft::UI::Dispatching::DispatcherQueue queue =
                Microsoft::UI::Dispatching::DispatcherQueue::GetForCurrentThread();
            if (!queue || !queue.TryEnqueue([]
                                            {
                                                RefreshQueued() = false;
                                                try
                                                {
                                                    // A template may still be initializing. The next full refresh
                                                    // checks live entries again before reporting failure.
                                                    ApplyEntries(ActiveLanguage(), true);
                                                }
                                                catch (hresult_error const& error)
                                                {
                                                    OutputDebugStringW((L"Could not localize new XAML: " + std::wstring(error.message()) + L"\r\n").c_str());
                                                }
                                            }))
            {
                OutputDebugStringW(L"Could not queue XAML localization.\r\n");
                return;
            }
            RefreshQueued() = true;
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
            L"Key",
            xaml_typename<hstring>(),
            xaml_typename<class_type>(),
            PropertyMetadata{
                box_value(hstring{}),
                PropertyChangedCallback{ &LiveLocalization::KeyChanged }
            });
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

    void LiveLocalization::KeyChanged(Microsoft::UI::Xaml::DependencyObject const& target, Microsoft::UI::Xaml::DependencyPropertyChangedEventArgs const& args)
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
            if (!key.empty())
            {
                const bool pending = !ActiveLanguage().empty();
                entries.push_back({ make_weak(target), key, pending });
                // XAML can assign x:Uid properties after the attached key during construction.
                if (pending) QueuePendingLocalization();
            }
        }
        catch (hresult_error const& error)
        {
            TrackingFailed() = true;
            OutputDebugStringW((L"Could not track localized XAML: " + std::wstring(error.message()) + L"\r\n").c_str());
        }
    }

    namespace
    {
        bool ApplyEntries(hstring const& language, bool pendingOnly)
        {
            using namespace Microsoft::UI::Xaml;
            using namespace Microsoft::UI::Xaml::Markup;
            using namespace Microsoft::Windows::ApplicationModel::Resources;

            const IXamlMetadataProvider provider = Application::Current().as<IXamlMetadataProvider>();
            ResourceManager manager{nullptr};
            ResourceMap resources{nullptr};
            ResourceContext context{nullptr};
            try
            {
                manager = ResourceManager{ResourceLoader::GetDefaultResourceFilePath()};
                resources = manager.MainResourceMap().GetSubtree(L"Resources");
                context = manager.CreateResourceContext();
                context.QualifierValues().Insert(L"Language", language);
            }
            catch (hresult_error const& error)
            {
                resources = nullptr;
                OutputDebugStringW((L"Using embedded XAML strings: " + std::wstring(error.message()) + L"\r\n").c_str());
            }

            constexpr std::array<std::wstring_view, 10> properties{
                L"Text", L"Content", L"Title", L"Header", L"Description", L"CloseButtonText",
                L"PrimaryButtonText", L"PlaceholderText", L"Message", L"Label" };
            auto& entries = Entries();
            std::erase_if(entries, [](Entry const& entry)
                          {
                              return !entry.target.get();
                          });
            // Setting a property can instantiate another template and register new elements.
            std::vector<Entry> snapshot;
            for (Entry& entry : entries)
            {
                if (pendingOnly && !entry.pending) continue;
                snapshot.push_back(entry);
                entry.pending = false;
            }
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
                    const auto lookup = [&](std::wstring_view property, std::wstring_view pathProperty) -> std::optional<std::wstring>
                    {
                        if (resources && context)
                        {
                            try
                            {
                                const hstring path{std::wstring(entry.key) + L"/" + std::wstring(pathProperty)};
                                if (const ResourceCandidate candidate = resources.TryGetValue(path, context))
                                    return std::wstring(candidate.ValueAsString());
                                // Unpackaged deployments may not have a PRI candidate for this key.
                            }
                            catch (hresult_error const& error)
                            {
                                OutputDebugStringW((L"XAML resource lookup failed: " + std::wstring(error.message()) + L"\r\n").c_str());
                            }
                        }
                        const std::wstring key = std::wstring(entry.key) + L"." + std::wstring(property);
                        return ::Osmium::Core::LocalizationService::GetEmbeddedString(key, std::wstring_view(language));
                    };
                    bool applied = false;
                    for (std::wstring_view property : properties)
                    {
                        const std::optional<std::wstring> value = lookup(property, property);
                        if (!value) continue;
                        const IXamlMember member = FindMember(type, hstring(property));
                        if (!member)
                        {
                            complete = false;
                            OutputDebugStringW((L"Cannot localize XAML property " + std::wstring(entry.key) + L"." + std::wstring(property) + L"\r\n").c_str());
                            continue;
                        }
                        member.SetValue(target, box_value(hstring{*value}));
                        applied = true;
                    }
                    if (const std::optional<std::wstring> name = lookup(
                        L"[using:Microsoft.UI.Xaml.Automation]AutomationProperties.Name",
                        L"[using:Microsoft.UI.Xaml.Automation]AutomationProperties/Name"))
                    {
                        Microsoft::UI::Xaml::Automation::AutomationProperties::SetName(target, hstring{*name});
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
                catch (std::exception const& error)
                {
                    complete = false;
                    OutputDebugStringA(error.what());
                }
            }
            return complete;
        }
    }

    bool LiveLocalization::Refresh(hstring const& language)
    {
        ActiveLanguage() = language;
        return ApplyEntries(language, false);
    }
}
