// Title row for windows and dialogs on Android.
//
// Android draws no title bar, so there is nothing to drag and no X to tap.
// The row has the caption, which moves the window when dragged, and an X.

#ifndef _TITLE_ROW_H_
#define _TITLE_ROW_H_

#ifdef __OCPN__ANDROID__
#define OWN_TITLE_ROW
#endif

#ifdef OWN_TITLE_ROW

#include <functional>

#include <wx/wx.h>
#include <wx/aui/aui.h>
#include <wx/scrolwin.h>

#ifdef __OCPN__ANDROID__
#include <wx/qt/private/wxQtGesture.h>
#endif

class TitleRow : public wxPanel
{
public:
    // getRect: the window's rectangle on the screen, move: put its top left
    // corner at this point, close: the X was tapped.
    TitleRow( wxWindow *parent, const wxString& caption,
              std::function<wxRect()> getRect,
              std::function<void( const wxPoint& )> move,
              std::function<void()> close ) :
        wxPanel( parent, wxID_ANY ),
        m_getRect( getRect ), m_move( move ), m_close( close ),
        m_dragging( false )
    {
        const int height = 2 * GetCharHeight();
        wxBoxSizer *sizer = new wxBoxSizer( wxHORIZONTAL );
        m_text = new wxStaticText( this, wxID_ANY, caption, wxDefaultPosition,
                                   wxDefaultSize, wxST_NO_AUTORESIZE );
        // A long caption must not make the window wider
        m_text->SetMinSize( wxSize( 4 * GetCharWidth(), height ) );
        sizer->Add( m_text, 1, wxEXPAND | wxLEFT, 5 );
        m_button = new wxButton( this, wxID_ANY, "X", wxDefaultPosition,
                                 wxSize( height, height ) );
        m_button->SetMinSize( wxSize( height, height ) );
        sizer->Add( m_button, 0, wxALIGN_CENTER_VERTICAL, 0 );
        SetSizer( sizer );

        m_button->Connect( wxEVT_COMMAND_BUTTON_CLICKED,
                           wxCommandEventHandler( TitleRow::OnClose ), NULL, this );
        m_text->Connect( wxEVT_LEFT_DOWN, wxMouseEventHandler( TitleRow::OnMouse ), NULL, this );
        m_text->Connect( wxEVT_LEFT_UP, wxMouseEventHandler( TitleRow::OnMouse ), NULL, this );
        m_text->Connect( wxEVT_MOTION, wxMouseEventHandler( TitleRow::OnMouse ), NULL, this );
#ifdef __OCPN__ANDROID__
        m_text->GetHandle()->setAttribute( Qt::WA_AcceptTouchEvents );
        m_text->GetHandle()->grabGesture( Qt::PanGesture );
        m_text->Connect( wxEVT_QT_PANGESTURE,
                         (wxObjectEventFunction)(wxEventFunction)&TitleRow::OnPan, NULL, this );
#endif
    }

    void SetCaption( const wxString& caption )
    {
        if ( m_text->GetLabel() != caption ) m_text->SetLabel( caption );
    }

    int GetRowHeight() const { return 2 * GetCharHeight(); }

private:
    void StartDrag( const wxPoint& finger )
    {
        m_dragging = true;
        m_startFinger = finger;
        m_startPos = m_getRect().GetPosition();
    }

    void DragTo( const wxPoint& finger )
    {
        if ( !m_dragging ) return;
        const wxSize screen = ::wxGetDisplaySize();
        const wxRect rect = m_getRect();
        wxPoint pos = m_startPos + finger - m_startFinger;
        // A window wider than the screen can be pulled left to reach the X.
        // The title itself always stays on the screen.
        const int spare = screen.x - rect.width;
        pos.x = wxMax( wxMin( 0, spare ), wxMin( pos.x, wxMax( 0, spare ) ) );
        pos.y = wxMax( 0, wxMin( pos.y, screen.y - GetRowHeight() ) );
        if ( pos != rect.GetPosition() ) m_move( pos );
    }

    void OnClose( wxCommandEvent& WXUNUSED( event ) ) { m_close(); }

#ifdef __OCPN__ANDROID__
    void OnPan( wxQT_PanGestureEvent& event )
    {
        switch ( event.GetState() ) {
        case GestureStarted:
            StartDrag( event.GetCursorPos() );
            break;
        case GestureUpdated:
            DragTo( event.GetCursorPos() );
            break;
        default:
            m_dragging = false;
            break;
        }
    }
#endif

    // In case the touch arrives as a mouse event instead of a gesture
    void OnMouse( wxMouseEvent& event )
    {
        if ( event.LeftDown() )
            StartDrag( ::wxGetMousePosition() );
        else if ( event.LeftUp() )
            m_dragging = false;
        else if ( event.LeftIsDown() )
            DragTo( ::wxGetMousePosition() );
    }

    std::function<wxRect()> m_getRect;
    std::function<void( const wxPoint& )> m_move;
    std::function<void()> m_close;
    bool m_dragging;
    wxPoint m_startFinger, m_startPos;
    wxStaticText *m_text;
    wxButton *m_button;
};

// Title row for a window that is a pane of OpenCPN's wxAuiManager
inline TitleRow *NewPaneTitleRow( wxWindow *window, wxAuiManager *mgr,
                                  const wxString& caption, std::function<void()> close )
{
    return new TitleRow( window, caption,
        [window, mgr]() {
            wxAuiPaneInfo& pane = mgr->GetPane( window );
            if ( pane.IsOk() && pane.frame ) return pane.frame->GetRect();
            return wxRect( window->ClientToScreen( wxPoint( 0, 0 ) ), window->GetSize() );
        },
        [window, mgr]( const wxPoint& pos ) {
            wxAuiPaneInfo& pane = mgr->GetPane( window );
            if ( !pane.IsOk() ) return;
            // Not dockable, or it would stick to the screen edge when moved there
            pane.FloatingPosition( pos ).Float().Dockable( false );
            mgr->Update();
        },
        close );
}

// Call at the end of a dialog's constructor: adds the title row, and keeps
// the dialog within the screen so that OK and Cancel can be reached.
// wanted: size to use if there is room, for contents that scroll.
// The X cancels a modal dialog; any other gets a close event, as on a desktop.
inline void AddDialogTitleRow( wxDialog *dialog, const wxSize& wanted = wxDefaultSize )
{
    TitleRow *row = new TitleRow( dialog, dialog->GetTitle(),
        [dialog]() { return dialog->GetRect(); },
        [dialog]( const wxPoint& pos ) { dialog->Move( pos ); },
        [dialog]() {
            if ( dialog->IsModal() ) dialog->EndModal( wxID_CANCEL );
            else dialog->Close();
        } );
    dialog->GetSizer()->Insert( 0, row, 0, wxEXPAND, 0 );
    dialog->SetMinSize( wxDefaultSize );
    dialog->Fit();

    const wxSize screen = ::wxGetDisplaySize();
    wxSize size = dialog->GetSize();
    size.IncTo( wanted );
    size.DecTo( wxSize( screen.x - 2 * dialog->GetCharWidth(),
                        screen.y - 3 * dialog->GetCharHeight() ) );
    dialog->SetSize( size );
    dialog->Layout();
    dialog->Move( wxPoint( ( screen.x - size.x ) / 2, ( screen.y - size.y ) / 2 ) );
}

// A preferences page that scrolls when it does not fit on the screen
inline wxPanel *NewScrolledPage( wxWindow *parent )
{
    wxScrolledWindow *page = new wxScrolledWindow( parent, wxID_ANY, wxDefaultPosition,
        wxDefaultSize, wxTAB_TRAVERSAL | wxHSCROLL | wxVSCROLL );
    page->SetScrollRate( 1, 1 );
    return page;
}

// For a dialog whose contents are on a NewScrolledPage: they scroll if the
// screen is too small, the buttons (if any) stay visible below them.
inline void AddDialogPage( wxDialog *dialog, wxWindow *page, wxSizer *buttons = NULL )
{
    wxBoxSizer *sizer = new wxBoxSizer( wxVERTICAL );
    sizer->Add( page, 1, wxEXPAND, 0 );
    wxSize wanted = page->GetSizer()->GetMinSize()
        + wxSize( 4 * dialog->GetCharWidth(), 4 * dialog->GetCharHeight() );
    if ( buttons ) {
        sizer->Add( buttons, 0, wxALIGN_RIGHT | wxALL, 5 );
        wanted.y += buttons->GetMinSize().y + 10;
    }
    dialog->SetSizer( sizer );
    AddDialogTitleRow( dialog, wanted );
}

#endif  // OWN_TITLE_ROW

#endif  // _TITLE_ROW_H_
