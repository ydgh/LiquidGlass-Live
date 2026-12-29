#include "Focus.h"
#include <unknwn.h>
#include <inspectable.h>
#include <dwmapi.h>
#include <DispatcherQueue.h>
#include <windows.ui.composition.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Foundation.Numerics.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <winrt/Windows.System.h>
#include <winrt/Windows.UI.h>
#include <winrt/Windows.UI.Composition.h>
#include <winrt/Windows.UI.Composition.Desktop.h>
#include <winrt/Windows.UI.ViewManagement.h>
#include <new>

namespace live
{
    namespace sys=winrt::Windows::System;
    namespace comp=winrt::Windows::UI::Composition;
    namespace core=winrt::Windows::Foundation;

    struct Backdrop::Impl
    {
        sys::DispatcherQueueController controller{nullptr};
        comp::Compositor compositor{nullptr};
        comp::Desktop::DesktopWindowTarget target{nullptr};
        comp::ContainerVisual root{nullptr};
        comp::SpriteVisual material{nullptr};
        comp::CompositionBackdropBrush background{nullptr};
        struct Patch
        {
            comp::SpriteVisual tile{nullptr};
            Rect rect{};
        };
        std::array<Patch,coverage::maxAreas> patches{};
        int patchCount{};
        // A translucent base keeps the native desktop and unsupported windows
        // readable. Only the regions feeding a DWM view need an opaque blur
        // underneath, or unshifted text would appear behind the refraction.
        void Patches(const coverage::Areas* maskAreas)
        {
            const int required=maskAreas?maskAreas->count:0;
            for (int i=0;i<required;++i)
            {
                auto& p=patches[i];
                const Rect r=maskAreas->rects[i];
                if (!p.tile)
                {
                    p.tile=compositor.CreateSpriteVisual();
                    p.tile.Brush(background);
                    root.Children().InsertAtTop(p.tile);
                }
                if (!coverage::Equal(r,p.rect))
                {
                    p.tile.Offset({float(r.x0),float(r.y0),0.f});
                    p.tile.Size({float(r.x1-r.x0),float(r.y1-r.y0)});
                    p.rect=r;
                }
                if (i>=patchCount) p.tile.IsVisible(true);
            }
            for (int i=required;i<patchCount;++i) patches[i].tile.IsVisible(false);
            patchCount=required;
        }
        comp::CompositionRoundedRectangleGeometry mask{nullptr};
        bool apartment{};
        float opacity{1.f};
        Box box{};

        void Start(HWND window)
        {
            if (!sys::DispatcherQueue::GetForCurrentThread())
            {
                DispatcherQueueOptions cfg{sizeof(DispatcherQueueOptions),DQTYPE_THREAD_CURRENT,DQTAT_COM_NONE};
                winrt::check_hresult(CreateDispatcherQueueController(cfg,
                    reinterpret_cast<PDISPATCHERQUEUECONTROLLER*>(winrt::put_abi(controller))));
            }
            compositor=comp::Compositor();
            using Adapter=ABI::Windows::UI::Composition::Desktop::ICompositorDesktopInterop;
            using Target=ABI::Windows::UI::Composition::Desktop::IDesktopWindowTarget;
            auto adapter=compositor.as<Adapter>();
            winrt::check_hresult(adapter->CreateDesktopWindowTarget(window,TRUE,
                reinterpret_cast<Target**>(winrt::put_abi(target))));
            const BOOL enabled=TRUE;
            winrt::check_hresult(DwmSetWindowAttribute(window,DWMWA_USE_HOSTBACKDROPBRUSH,&enabled,sizeof(enabled)));
            background=compositor.CreateHostBackdropBrush();
            if (!background) throw winrt::hresult_error(E_NOTIMPL);
            mask=compositor.CreateRoundedRectangleGeometry();
            root=compositor.CreateContainerVisual();
            root.IsVisible(false);
            root.Clip(compositor.CreateGeometricClip(mask));
            material=compositor.CreateSpriteVisual();
            material.Brush(background);
            root.Children().InsertAtBottom(material);
            target.Root(root);
        }

        void Stop() noexcept
        {
            if (!controller) return;
            try
            {
                auto action=controller.ShutdownQueueAsync();
                // Threads with their own DispatcherQueue must keep pumping until shutdown.
                while (action.Status()==core::AsyncStatus::Started)
                {
                    MsgWaitForMultipleObjectsEx(0,nullptr,20,QS_ALLINPUT,MWMO_INPUTAVAILABLE);
                    MSG m{};
                    for (int i=0;i<64 && PeekMessageW(&m,nullptr,0,0,PM_REMOVE);++i)
                    {
                        TranslateMessage(&m);
                        DispatchMessageW(&m);
                    }
                }
                action.GetResults();
            }
            catch (...) {}
            controller=nullptr;
        }

        ~Impl() noexcept
        {
            try { if (target) target.Root(nullptr); } catch (...) {}
            mask=nullptr;
            for (auto& p:patches) p.tile=nullptr;
            material=nullptr;
            root=nullptr;
            background=nullptr;
            target=nullptr;
            try { if (compositor) compositor.Close(); } catch (...) {}
            compositor=nullptr;
            Stop();
            if (apartment) winrt::uninit_apartment();
        }
    };

    void Backdrop::Setup(HWND window,bool compatibility) noexcept
    {
        m_owner=window;
        m_compat=compatibility;
        if (m_compat) { m_status=L"Compatibility mode"; return; }
        m_ptr=new(std::nothrow) Impl;
        if (!m_ptr) { m_error=E_OUTOFMEMORY; m_status=L"Allocation"; return; }
        try
        {
            m_status=L"Initialize";
            winrt::init_apartment(winrt::apartment_type::single_threaded);
            m_ptr->apartment=true;
            CheckSettings();
        }
        catch (...) { m_error=winrt::to_hresult(); }
    }

    void Backdrop::CheckSettings() noexcept
    {
        if (m_compat || !m_ptr || FAILED(m_error)) return;
        try
        {
            m_status=L"System transparency";
            HIGHCONTRASTW hc{};
            hc.cbSize=sizeof(hc);
            const bool highContrast=SystemParametersInfoW(SPI_GETHIGHCONTRAST,sizeof(hc),&hc,0) &&
                                    (hc.dwFlags&HCF_HIGHCONTRASTON);
            m_allowed=!highContrast && winrt::Windows::UI::ViewManagement::UISettings().AdvancedEffectsEnabled();
            if (!m_allowed) { Sync({},false); m_status=L"Disabled by system"; return; }
            m_status=L"CreateHostBackdropBrush";
            if (!m_ptr->target) m_ptr->Start(m_owner);
            m_status=L"HostBackdropBrush";
        }
        catch (...)
        {
            m_error=winrt::to_hresult();
            m_allowed=false;
            Sync({},false);
        }
    }

    void Backdrop::Sync(Box b,bool show,float opacity,const coverage::Areas* areas) noexcept
    {
        show=show && m_allowed;
        if (!m_ptr || !m_ptr->material || (!show && !m_active)) return;
        try
        {
            const auto old=m_ptr->box;
            if (show && (b.width!=old.width || b.height!=old.height || b.radius!=old.radius))
            {
                const core::Numerics::float2 size{float(b.width),float(b.height)};
                m_ptr->root.Size(size);
                m_ptr->material.Size(size);
                m_ptr->mask.Size(size);
                m_ptr->mask.CornerRadius({float(b.radius),float(b.radius)});
                m_ptr->box=b;
            }
            if (show && m_ptr->opacity!=opacity)
            {
                m_ptr->material.Opacity(opacity);
                m_ptr->opacity=opacity;
            }
            if (show) m_ptr->Patches(areas);
            if (m_active!=show) m_ptr->root.IsVisible(show);
            m_active=show;
        }
        catch (...)
        {
            m_status=L"HostBackdropBrush layout";
            m_error=winrt::to_hresult();
            m_allowed=m_active=false;
            try { m_ptr->target.Root(nullptr); } catch (...) {}
        }
    }

    void Backdrop::Close() noexcept
    {
        m_allowed=m_active=false;
        auto ptr=m_ptr;
        m_ptr=nullptr;
        delete ptr;
        m_owner=nullptr;
    }
}
