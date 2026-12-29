#pragma once
#include <windows.h>
#include <cstdint>

namespace live
{
    inline constexpr UINT SourceChanged=WM_APP+144;

    class SourceMotion
    {
        // Out-of-context callbacks run on the thread that installed the hook.
        // Several independently moving windows may share that thread.
        inline static thread_local SourceMotion* s_first{};
        SourceMotion* m_next{};
        HWINEVENTHOOK m_move{},m_rect{};
        HWND m_lens{},m_source{};
        DWORD m_thread{};
        RECT m_frame{};
        ULONGLONG m_until{};
        bool m_pending{};

        static void CALLBACK Changed(HWINEVENTHOOK hook,DWORD event,HWND window,LONG object,LONG child,
                                     DWORD thread,DWORD)
        {
            auto self=s_first;
            while (self && hook!=self->m_move && hook!=self->m_rect) self=self->m_next;
            if (!self || window!=self->m_source || thread!=self->m_thread) return;
            if (hook==self->m_move && (event==EVENT_SYSTEM_MOVESIZESTART || event==EVENT_SYSTEM_MOVESIZEEND))
                self->m_until=GetTickCount64()+80;
            else if (hook!=self->m_rect || event!=EVENT_OBJECT_LOCATIONCHANGE ||
                     object!=OBJID_WINDOW || child!=0) return;
            if (!self->m_pending)
                self->m_pending=PostMessageW(self->m_lens,SourceChanged,0,0)!=FALSE;
        }

        void Attach(HWND lens,HWND source,RECT frame) noexcept
        {
            Stop();
            m_source=source;
            m_lens=lens;
            m_frame=frame;
            DWORD pid{};
            m_thread=GetWindowThreadProcessId(source,&pid);
            if (!pid || !m_thread) return;
            m_next=s_first;
            s_first=this;
            m_move=SetWinEventHook(EVENT_SYSTEM_MOVESIZESTART,EVENT_SYSTEM_MOVESIZEEND,
                nullptr,Changed,pid,m_thread,WINEVENT_OUTOFCONTEXT);
            m_rect=SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE,
                nullptr,Changed,pid,m_thread,WINEVENT_OUTOFCONTEXT);
        }

    public:
        SourceMotion()=default;
        SourceMotion(SourceMotion const&)=delete;
        SourceMotion& operator=(SourceMotion const&)=delete;
        ~SourceMotion() { Stop(); }

        void Stop() noexcept
        {
            auto link=&s_first;
            while (*link && *link!=this) link=&(*link)->m_next;
            if (*link) *link=m_next;
            m_next=nullptr;
            if (m_move) UnhookWinEvent(m_move);
            if (m_rect) UnhookWinEvent(m_rect);
            m_move=nullptr;
            m_rect=nullptr;
            m_lens=nullptr;
            m_source=nullptr;
            m_until=0;
            m_thread=0;
            m_pending=false;
        }

        bool Stable(HWND lens,HWND source,RECT frame) noexcept
        {
            if (source!=m_source || lens!=m_lens) Attach(lens,source,frame);
            m_pending=false;
            const auto now=GetTickCount64();
            GUITHREADINFO info{};
            info.cbSize=sizeof(info);
            const bool moving=m_thread && GetGUIThreadInfo(m_thread,&info) &&
                (info.flags&GUI_INMOVESIZE) && info.hwndMoveSize==source;
            if (moving || !EqualRect(&frame,&m_frame))
            {
                m_frame=frame;
                m_until=now+80;
            }
            return now>=m_until;
        }
    };
}
