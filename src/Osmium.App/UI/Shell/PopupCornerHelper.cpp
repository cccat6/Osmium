module;

#include <windows.h>

module Osmium.UI.Shell.PopupCornerHelper;

import std;
import winrt_base;
import winrt.Microsoft.UI.Dispatching;
import winrt.Microsoft.UI.Xaml;
import winrt.Microsoft.UI.Xaml.Controls;
import winrt.Microsoft.UI.Xaml.Input;
import winrt.Microsoft.UI.Xaml.Media;

namespace Osmium::UI::Shell
{
    namespace
    {
        constexpr double PopupRadius = 8.0;
        // XAML objects and their subscriptions belong to the current UI thread.
        struct AttachedControls
        {
            std::vector<winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::ComboBox>> m_combos;
            std::vector<winrt::weak_ref<winrt::Microsoft::UI::Xaml::Controls::MenuFlyout>> m_flyouts;
            std::vector<winrt::weak_ref<winrt::Microsoft::UI::Xaml::UIElement>> m_roots;
        };

        AttachedControls& Attached()
        {
            thread_local AttachedControls controls;
            return controls;
        }

        template<typename T>
        bool MarkAttached(std::vector<winrt::weak_ref<T>>& entries, T const& object)
        {
            std::erase_if(entries, [](auto const& entry) { return !entry.get(); });
            if (std::ranges::any_of(entries, [&object](auto const& entry) { return entry.get() == object; })) return false;
            entries.push_back(winrt::make_weak(object));
            return true;
        }

        void ScheduleRoundPopups(winrt::Microsoft::UI::Xaml::XamlRoot const& root,
            winrt::Microsoft::UI::Dispatching::DispatcherQueue const& queue)
        {
            if (!root) return;
            RoundOpenPopups(root);
            if (!queue) return;
            queue.TryEnqueue(winrt::Microsoft::UI::Dispatching::DispatcherQueuePriority::High,
                [root] { RoundOpenPopups(root); });
            queue.TryEnqueue(winrt::Microsoft::UI::Dispatching::DispatcherQueuePriority::Normal,
                [root] { RoundOpenPopups(root); });
        }

        void AttachComboBox(winrt::Microsoft::UI::Xaml::Controls::ComboBox const& combo)
        {
            if (!MarkAttached(Attached().m_combos, combo)) return;
            combo.DropDownOpened([](::winrt::Windows::Foundation::IInspectable const& sender,
                ::winrt::Windows::Foundation::IInspectable const&)
            {
                const auto control = sender.try_as<winrt::Microsoft::UI::Xaml::Controls::ComboBox>();
                if (control) ScheduleRoundPopups(control.XamlRoot(), control.DispatcherQueue());
            });
        }

        void AttachInteractionSource(winrt::Microsoft::UI::Xaml::DependencyObject current)
        {
            try
            {
                using namespace winrt::Microsoft::UI::Xaml;
                using namespace winrt::Microsoft::UI::Xaml::Controls;
                while (current)
                {
                    if (const auto combo = current.try_as<ComboBox>())
                    {
                        AttachComboBox(combo);
                        ScheduleRoundPopups(combo.XamlRoot(), combo.DispatcherQueue());
                        return;
                    }
                    if (const auto element = current.try_as<FrameworkElement>())
                    {
                        MenuFlyout menu{nullptr};
                        if (const Button button = element.try_as<Button>())
                        {
                            const auto flyout = button.Flyout();
                            if (flyout) menu = flyout.try_as<MenuFlyout>();
                        }
                        if (!menu)
                        {
                            const auto flyout = element.ContextFlyout();
                            if (flyout) menu = flyout.try_as<MenuFlyout>();
                        }
                        if (menu)
                        {
                            AttachMenuFlyoutCornerBehavior(menu, element);
                            ScheduleRoundPopups(element.XamlRoot(), element.DispatcherQueue());
                            return;
                        }
                    }
                    current = winrt::Microsoft::UI::Xaml::Media::VisualTreeHelper::GetParent(current);
                }
            }
            catch (const winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
            catch (const std::exception& error) { OutputDebugStringA(error.what()); }
        }

        void ApplyPopupCorners(winrt::Microsoft::UI::Xaml::UIElement const& child)
        {
            const winrt::Microsoft::UI::Xaml::CornerRadius corner{ PopupRadius };
            if (auto border = child.try_as<winrt::Microsoft::UI::Xaml::Controls::Border>()) border.CornerRadius(corner);
            if (auto menu = child.try_as<winrt::Microsoft::UI::Xaml::Controls::MenuFlyoutPresenter>()) menu.CornerRadius(corner);
            if (auto flyout = child.try_as<winrt::Microsoft::UI::Xaml::Controls::FlyoutPresenter>()) flyout.CornerRadius(corner);

            std::vector<winrt::Microsoft::UI::Xaml::DependencyObject> pending{ child };
            while (!pending.empty())
            {
                auto current = std::move(pending.back());
                pending.pop_back();
                if (auto popupBorder = current.try_as<winrt::Microsoft::UI::Xaml::Controls::Border>();
                    popupBorder && popupBorder.Name() == L"PopupBorder") popupBorder.CornerRadius(corner);
                const auto count = winrt::Microsoft::UI::Xaml::Media::VisualTreeHelper::GetChildrenCount(current);
                for (int index = 0; index < count; ++index)
                    pending.push_back(winrt::Microsoft::UI::Xaml::Media::VisualTreeHelper::GetChild(current, index));
            }
        }
    }

    void RoundOpenPopups(winrt::Microsoft::UI::Xaml::XamlRoot const& root) noexcept
    {
        if (!root) return;
        try
        {
            for (auto const& popup : winrt::Microsoft::UI::Xaml::Media::VisualTreeHelper::GetOpenPopupsForXamlRoot(root))
                if (auto child = popup.Child()) ApplyPopupCorners(child);
        }
        catch (const winrt::hresult_error& error)
        {
            OutputDebugStringW(error.message().c_str());
        }
        catch (const std::exception& error)
        {
            OutputDebugStringA(error.what());
        }
        catch (...)
        {
            OutputDebugStringW(L"Could not round popup corners.\r\n");
        }
    }

    void AttachMenuFlyoutCornerBehavior(winrt::Microsoft::UI::Xaml::Controls::MenuFlyout const& flyout,
                                        winrt::Microsoft::UI::Xaml::FrameworkElement const& anchor)
    {
        if (!flyout || !anchor || !MarkAttached(Attached().m_flyouts, flyout)) return;
        flyout.Opened([weak = winrt::make_weak(anchor)](::winrt::Windows::Foundation::IInspectable const&,
            ::winrt::Windows::Foundation::IInspectable const&)
        {
            if (const auto element = weak.get())
                ScheduleRoundPopups(element.XamlRoot(), element.DispatcherQueue());
        });
    }

    void AttachPopupCornerTree(winrt::Microsoft::UI::Xaml::DependencyObject const& root)
    {
        if (!root) return;
        try
        {
            std::vector<winrt::Microsoft::UI::Xaml::DependencyObject> pending{ root };
            while (!pending.empty())
            {
                auto current = std::move(pending.back());
                pending.pop_back();
                if (auto combo = current.try_as<winrt::Microsoft::UI::Xaml::Controls::ComboBox>()) AttachComboBox(combo);
                const auto count = winrt::Microsoft::UI::Xaml::Media::VisualTreeHelper::GetChildrenCount(current);
                for (int index = 0; index < count; ++index)
                    pending.push_back(winrt::Microsoft::UI::Xaml::Media::VisualTreeHelper::GetChild(current, index));
            }
        }
        catch (const winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }
    }

    void AttachPopupCornerBehavior(winrt::Microsoft::UI::Xaml::Window const& window)
    {
        try
        {
            if (!window) return;
            const auto root = window.Content();
            if (!root || !MarkAttached(Attached().m_roots, root)) return;
            const auto pointerHandler = [](::winrt::Windows::Foundation::IInspectable const&,
                winrt::Microsoft::UI::Xaml::Input::PointerRoutedEventArgs const& args)
            {
                if (const auto source = args.OriginalSource().try_as<winrt::Microsoft::UI::Xaml::DependencyObject>())
                    AttachInteractionSource(source);
            };
            const auto keyHandler = [](::winrt::Windows::Foundation::IInspectable const&,
                winrt::Microsoft::UI::Xaml::Input::KeyRoutedEventArgs const& args)
            {
                if (const auto source = args.OriginalSource().try_as<winrt::Microsoft::UI::Xaml::DependencyObject>())
                    AttachInteractionSource(source);
            };
            root.PointerPressed(pointerHandler);
            root.KeyDown(keyHandler);
            if (const auto element = root.try_as<winrt::Microsoft::UI::Xaml::FrameworkElement>())
                element.Loaded([](::winrt::Windows::Foundation::IInspectable const& sender,
                    winrt::Microsoft::UI::Xaml::RoutedEventArgs const&)
                {
                    AttachPopupCornerTree(sender.try_as<winrt::Microsoft::UI::Xaml::DependencyObject>());
                });
            AttachPopupCornerTree(root);
            RoundOpenPopups(root.XamlRoot());
        }
        catch (const winrt::hresult_error& error) { OutputDebugStringW(error.message().c_str()); }
        catch (const std::exception& error) { OutputDebugStringA(error.what()); }
    }
}
