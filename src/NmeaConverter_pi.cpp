
/******************************************************************************
 * updated: 25-04-2015
 * Project:  OpenCPN
 * Purpose:  nmeaTranslate Plugin
 * Author:   Dirk Smits
 *
 ***************************************************************************
 *   Copyright (C) 2015 by Dirk Smits   *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02110-1301,  USA.         *
 ***************************************************************************
 */



#include <wx/tokenzr.h>
#include <algorithm>    // std::max
#include <cmath>
#include "NmeaConverter_pi.h"
#include "title_row.h"
#include "icons.h"

extern "C" DECL_EXP opencpn_plugin* create_pi(void *ppimgr)
{
    return new NmeaConverter_pi(ppimgr);
}

extern "C" DECL_EXP void destroy_pi(opencpn_plugin* p)
{
    delete p;
}

NmeaConverter_pi::NmeaConverter_pi(void *ppimgr):opencpn_plugin_118(ppimgr)
{
          // Create the PlugIn icons
      initialize_images();
}

int NmeaConverter_pi::Init(void)
{
    prefDlg = NULL;
    p_nmeaSendObjectDlg=NULL;
    b_CheckChecksum = true;
    //    Get a pointer to the opencpn configuration object
    m_pconfig = GetOCPNConfigObject();
    //    And load the configuration items
    LoadConfig();
    return ( WANTS_NMEA_SENTENCES | WANTS_PREFERENCES );
}

bool NmeaConverter_pi::DeInit(void)
{
    ClearAllObjectsInMap();
    return true;
}

int NmeaConverter_pi::GetAPIVersionMajor()
{
     return OCPN_API_VERSION_MAJOR;
}

int NmeaConverter_pi::GetAPIVersionMinor()
{
     return OCPN_API_VERSION_MINOR;
}

int NmeaConverter_pi::GetPlugInVersionMajor()
{
      return PLUGIN_VERSION_MAJOR;
}

int NmeaConverter_pi::GetPlugInVersionMinor()
{
      return PLUGIN_VERSION_MINOR;
}

int NmeaConverter_pi::GetPlugInVersionPatch()
{
      return PLUGIN_VERSION_PATCH;
}

int NmeaConverter_pi::GetPlugInVersionPost()
{
      return PLUGIN_VERSION_TWEAK;
}

wxString NmeaConverter_pi::GetCommonName()
{
      return _("NmeaConverter_pi");
}

wxString NmeaConverter_pi::GetShortDescription()
{
      return _("Plugin for manipulating nmea sentences");
}

wxString NmeaConverter_pi::GetLongDescription()
{
      return _T("Plugin for manipulating nmea sentences.\n\
Cherry picking from existing sentences, calculate new data with\n\
spreadsheet like formulas or just plain send  new sentences.\n\
Not easy, although it is easy to make errors and crash OpenCPN");

}

wxBitmap *NmeaConverter_pi::GetPlugInBitmap()
{
      return _img_nmeaconverter_pi;
}

// The sentence without "*hh" at the end, if it has one
static wxString StripChecksum( const wxString &sentence )
{
    size_t len = sentence.Length();
    if ( len > 3 && sentence[len - 3] == '*' )
        return sentence.Left( len - 3 );
    return sentence;
}

void NmeaConverter_pi::SetNMEASentence(wxString &sentence)
{
    wxString s = sentence; //local copy of sentence
    s.Trim(); // Removes white-space (space, tabs, form feed, newline and carriage return)
    if ( b_CheckChecksum )
    {
        if ( nmeaIsValid( s ) )
        {
            //send to all objects
            for ( auto const &ent1 : ObjectMap)
                ent1.second->SetNMEASentence(s);
                //objit->second->SetNMEASentence(s);
        }
    }
    else
    {
        // Not checked, but never part of the last field
        s = StripChecksum( s );
        for ( auto const &ent1 : ObjectMap)
                ent1.second->SetNMEASentence(s);
    }

}

void NmeaConverter_pi::SendNMEASentence(wxString sentence)
{
    sentence.Trim();
    if ( sentence.IsEmpty() )
        return;
    wxString Checksum = ComputeChecksum(sentence);
    sentence = sentence.Append(wxT("*"));
    sentence = sentence.Append(Checksum);
    sentence = sentence.Append(wxT("\r\n"));
    PushNMEABuffer(sentence);
}

bool NmeaConverter_pi::nmeaIsValid( wxString &sentence)
{
    bool r = false;
    wxString s = sentence;
    wxString checksum;
    if ( s.Length() > 3 && s[s.Length() - 3] == '*' )
    {
        checksum = s.Right(2);
        s = s.Left( s.Length() -3 );
        if ( ComputeChecksum( s ).IsSameAs( checksum, false ) )
        {
            r = true;
        }
    }
    else
        r = true; // if no checksum available then result is also true
    sentence = s;
    return r;
}

int NmeaConverter_pi::AddObjectToMap( nmeaSendObj* object, SentenceSendMode Mode, int RepTime, bool Degr)
{
    // One above the highest index in use: after a delete, size() can be in use already.
    int index = 0;
    for ( auto const &ent1 : ObjectMap )
        index = std::max( index, ent1.first + 1 );
    ObjectMap[index] = object;
    object->SetSendMode( Mode );
    object->SetRepeatTime( RepTime );
    object->UseDegrees = Degr;
    return index;
}
void NmeaConverter_pi::ClearAllObjectsInMap()
{
    for ( auto const &ent1 : ObjectMap )
        delete ent1.second;
    ObjectMap.clear();
}
wxString NmeaConverter_pi::ComputeChecksum( wxString sentence )
{
    unsigned char calculated_checksum = 0;
    if ( sentence.IsEmpty() )
        return wxT("00");
    for(wxString::const_iterator i = sentence.begin()+1; i != sentence.end() && *i != '*'; ++i)
        calculated_checksum ^= static_cast<unsigned char> (*i);

   return( wxString::Format(_("%02X"), calculated_checksum) );
}


void NmeaConverter_pi::ShowPreferencesDialog( wxWindow* parent )
{
    LoadConfig();
    if ( prefDlg == NULL )
    {
        prefDlg = new PreferenceDlg(this, parent);
    }

    if ( prefDlg->ShowModal() == wxID_OK )
    {
        SaveConfig();
    }
    //DialogWindows are deleted after closing?? So we do it here and set pointers to NULL
    try
    {
        prefDlg->Destroy();
        prefDlg = NULL;
 //       p_nmeaSendObjectDlg->Destroy();
    }
    catch(...)
    { wxPuts(_("Dlg already deleted:_)"));}

    prefDlg = NULL;
//    p_nmeaSendObjectDlg=NULL;
}

bool NmeaConverter_pi::SaveConfig( void )
{
    wxFileConfig *pConf = (wxFileConfig *) m_pconfig;
    int count = (int) ObjectMap.size();
    int i = 1;
    if( pConf )
    {
        pConf->SetPath( _T("/PlugIns/NmeaConverter") );
        pConf->Write( _T("DoUseCheckSums"), b_CheckChecksum );
        pConf->Write( _T("ObjectCount" ), count );
        for( objit = ObjectMap.begin(); objit != ObjectMap.end(); ++objit )
        {
            nmeaSendObj* CurrObj = objit->second;
            pConf->SetPath( wxString::Format( _T("/PlugIns/NmeaConverter/Object%d"), i  ) );
            pConf->Write( _T("FormatString"),CurrObj->GetFormatStr() );
            pConf->Write( _T("SendMode"),int(CurrObj->GetSendMode() ) );
            pConf->Write( _T("RepeatTime"),int(CurrObj->GetRepeatTime() ) );
            pConf->Write( _T("CalcDegrees"),bool(CurrObj->UseDegrees ) );
            pConf->Write( _T("Title"),CurrObj->Title );
            pConf->Write( _T("Enabled"),CurrObj->IsEnabled() );
            i++;
        }
        return true;
    } else
        return false;
}

bool NmeaConverter_pi::LoadConfig( void )
{
    wxFileConfig *pConf = (wxFileConfig *) m_pconfig;

    if( pConf ) {
        pConf->SetPath( _T("/PlugIns/NmeaConverter") );
        pConf->Read( _T("DoUseCheckSums"), &b_CheckChecksum, true );
        int o_cnt;
        pConf->Read( _T("ObjectCount"), &o_cnt, -1 );
        ClearAllObjectsInMap();
        for( int i = 1; i <= o_cnt; i++ )
        {
            pConf->SetPath( wxString::Format( _T("/PlugIns/NmeaConverter/Object%d"), i  ) );
            wxString FormatS;
            pConf->Read( _T("FormatString"), &FormatS, wxEmptyString );
            int SendModeInt;
            pConf->Read( _T("SendMode"), &SendModeInt, int(ALLVAL) );
            int RepTime;
            pConf->Read( _T("RepeatTime"), &RepTime, 1 );
            bool UseDeg;
            pConf->Read( _T("CalcDegrees"), &UseDeg, false );
            bool Enable;
            pConf->Read( _T("Enabled"), &Enable, true );
            nmeaSendObj* object = new nmeaSendObj( this, FormatS );
            pConf->Read( _T("Title"), &object->Title, wxEmptyString );
            object->SetEnabled( Enable );
            AddObjectToMap( object, SentenceSendMode(SendModeInt), RepTime, UseDeg );

        }
        return true;
    } else
        return false;
}

//************************************************************************************
nmeaSendObj::nmeaSendObj()
{
}
nmeaSendObj::nmeaSendObj(NmeaConverter_pi* pi, wxString FormatStr)
{
    //set some variables
    plugin = pi;
    DlgActive = false;
    UseDegrees = false;
    Enabled = true;
    SendMode = ALLVAL;
    RepeatTime = 1;
    p_timer = NULL;
    ValidFormatStr = false;
    VarAlphaDigit = wxT("$ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789?");
    VarAlpha = wxT("$ABCDEFGHIJKLMNOPQRSTUVWXYZ?");
    VarDigit = wxT("0123456789");
    //parse Formatstring into arrays
    SetFormatString( FormatStr );
}
nmeaSendObj::~nmeaSendObj()
{
    if (p_timer != NULL)
    {
        localTimer* t = p_timer;
        delete t;
    }

}

void nmeaSendObj::SetFormatString(wxString FormatStr)
{
    if( FormatStr == wxEmptyString )
        FormatStr = wxT("$DummyFormat");
    FormatString=FormatStr;
    //find needed Variables
    NeededVariables = FindStartWithDollarSubSets( FormatStr, VarAlphaDigit);
    //find needed Sentences
    NeededSentences.Clear();
    unsigned int i = 0;

    while ( i < NeededVariables.Count() )
    {
        unsigned int j = 0;
        while (( ( VarAlpha.Find(NeededVariables[i].Mid(j,1)) >= 0 ) ) &&
                (j < NeededVariables[i].Length()-1))
          j++;

        if ( NeededSentences.Index( NeededVariables[i].Mid(0,j) ) == wxNOT_FOUND )
            NeededSentences.Add( NeededVariables[i].Mid(0,j) );
        i++;
    }
    NeededSentencesMinusReceived = NeededSentences;
}

wxArrayString nmeaSendObj::FindStartWithDollarSubSets(wxString FormatStr, wxString AllowdCharStr)
{  //Find pieces of text starting with'$' wich are the variables used
    size_t startpos=2;

    wxArrayString ReturnArray;

    {
        while ( (FormatStr.find( wxT("$"), startpos ) != (size_t)wxNOT_FOUND) &&( startpos < FormatStr.Length() ))
        {
            startpos = FormatStr.find( wxT("$"), startpos );
            size_t i = startpos;

            while ( ( AllowdCharStr.find(FormatStr.Mid(i,1)) != (size_t)wxNOT_FOUND ) &
                    ( i < FormatStr.Length() ) )
            {
                i++;
            }

            wxString SubString= FormatStr.SubString( startpos, i-1 );
            // Check if Substring has a valid value. Should end with a digit
            long test = 0;
            wxString s;
            SplitStringAlphaDigit(SubString, s, test);
            if (( test > 0 ) && (SubString.Length() > 4))
                if ( ReturnArray.Index( SubString ) == wxNOT_FOUND )
                    {
                        ReturnArray.Add( SubString );
                    }
            startpos = i;
        }
    }
    return ReturnArray;
}
void nmeaSendObj::SplitStringAlphaDigit(wxString theStr, wxString &alpha, long &digiti)
{
    wxString digit;
    for ( unsigned int i = 0; i < theStr.length(); i++ )
        if ( VarAlpha.Find(theStr.Mid(i,1)) != wxNOT_FOUND )
            alpha.Append( theStr.Mid(i,1) );
        else if ( VarDigit.Find(theStr.Mid(i,1)) != wxNOT_FOUND )
            digit.Append( theStr.Mid(i,1) );
    if(!digit.ToLong(&digiti)) { digiti=-1; }
}

static int CompareLongestFirst( const wxString &a, const wxString &b )
{
    return (int)b.Length() - (int)a.Length();
}

void nmeaSendObj::SetNMEASentence(wxString &sentence)
{
    // OpenCPN sends our own output back to us. Ignore it, or a formula that reads the
    // sentence it writes would trigger itself forever.
    int own = SentSentences.Index( StripChecksum( sentence ) );
    if ( own != wxNOT_FOUND )
    {
        SentSentences.RemoveAt( own );
        return;
    }
    if ( !Enabled && !DlgActive )
        return;

    unsigned int i = 0;
    while ( i < NeededSentences.GetCount() )
    {
        wxString s = sentence.Left( NeededSentences[i].Length() );
        if  ( s.Matches(NeededSentences[i]) ) //we have a wildcard match
        {
            ReceivedSentencesMap[NeededSentences[i]] = sentence; //save sentence
            int j = NeededSentencesMinusReceived.Index(NeededSentences[i]);
            if (  j != wxNOT_FOUND ){//!= wxNOT_FOUND )
                NeededSentencesMinusReceived.RemoveAt(j);
            }
        }
        i++;
    }
    // Without variables there is nothing to wait for: such a formula is only sent by the
    // timer. In the dialog it is still calculated, to show the result.
    if ( NeededSentencesMinusReceived.IsEmpty() && SendMode == ALLVAL &&
         ( DlgActive || !NeededSentences.IsEmpty() ) )
    {
        ComputeOutputSentence();
        NeededSentencesMinusReceived = NeededSentences;
    }
}

// Digits with at most one decimal point and an optional sign
static bool IsPlainNumber( const wxString &s )
{
    size_t digits = 0, points = 0;
    for ( size_t i = 0; i < s.Length(); i++ )
    {
        if ( wxIsdigit( s[i] ) )
            digits++;
        else if ( s[i] == '.' )
            points++;
        else if ( i > 0 || ( s[i] != '-' && s[i] != '+' ) )
            return false;
    }
    return digits > 0 && points <= 1;
}

// Always with a decimal point, also in locales that use a comma. minDigits is the minimum
// number of digits before the decimal point.
static wxString FormatNumber( double value, size_t decimals, size_t minDigits )
{
    wxString result = wxString::FromCDouble( std::fabs( value ), (int)decimals );
    size_t digits = result.BeforeFirst( '.' ).Length();
    if ( digits < minDigits )
        result.Pad( minDigits - digits, '0', false );
    if ( value < 0 && result.find_first_of( wxT("123456789") ) != wxString::npos )
        result.Prepend( wxT("-") );
    return result;
}

void nmeaSendObj::ComputeOutputSentence()
{
    // Disabled: send nothing. In the dialog it is still calculated, to show the result.
    if ( !Enabled && !DlgActive )
        return;

    wxString sendFormat = FormatString;
    //iterate through variables and update values
    //The variablesArray is set in SetFormatString()
    //Longest name first, otherwise $GPRMC1 is also replaced inside $GPRMC10
    wxArrayString Variables = NeededVariables;
    Variables.Sort( CompareLongestFirst );
    for( int i = 0; i < (int)Variables.GetCount(); i++ )
    {
        //split variable inname and number
        wxString Varkey = Variables[i];
        wxString SenteceKey;
        long FieldNo;
        SplitStringAlphaDigit( Varkey, SenteceKey, FieldNo);

        //put nmea sentence in array. each field in separate cell
        wxArrayString nmeatokenarray; //array with tokenized nmea sentence
        wxString s = ReceivedSentencesMap[SenteceKey];
        wxStringTokenizer tkznmea(s, wxT(","), wxTOKEN_RET_EMPTY_ALL);
        while ( tkznmea.HasMoreTokens() )
            nmeatokenarray.Add( tkznmea.GetNextToken() );
        //replace variable name by value
        if ((long)nmeatokenarray.GetCount() > FieldNo )
            sendFormat.Replace( Varkey , nmeatokenarray[FieldNo] );
        else
            sendFormat.Replace( Varkey , wxT("noData") );
    }
    //by now the variables in our formatstr are replaced by values.

    //split formatstring in fields, so we can calculate each field apart
    wxArrayString formattokenarray;
    wxStringTokenizer tkzformat(sendFormat, wxT(","), wxTOKEN_RET_EMPTY_ALL);
    while ( tkzformat.HasMoreTokens() ) {
        wxString tkk = tkzformat.GetNextToken();
        formattokenarray.Add(tkk);
    }
    for (int j=1 ; j < (int)formattokenarray.GetCount(); j++)
    {
        wxString s = formattokenarray[j];
        // A plain number needs no calculation: pass it on exactly as received.
        wxString number = s;
        number.Trim().Trim( false );
        if ( IsPlainNumber( number ) )
        {
            formattokenarray[j] = number;
            continue;
        }

        // The result gets as many decimals as the number with the most decimals, and is
        // padded with zeros to the width of the widest number with leading zeros.
        // It is never cut off.
        size_t NoOfDecimals = 0;
        size_t NoOfDigits = 0;
        size_t i = 0;
        while ( i < s.Length() )
        {
            wxString temp_s;
            while ( i < s.Length() && ( wxIsdigit( s[i] ) || s[i] == '.' ) )
                temp_s.Append( s[i++] );
            if ( temp_s.IsEmpty() )
            {
                i++;
                continue;
            }
            size_t intDigits = temp_s.BeforeFirst( '.' ).Length();
            if ( intDigits < temp_s.Length() )
                NoOfDecimals = std::max( NoOfDecimals, temp_s.Length() - intDigits - 1 );
            if ( intDigits > 1 && temp_s[0] == '0' )
                NoOfDigits = std::max( NoOfDigits, intDigits );
        }

        wxEcEngine calc;
        if (UseDegrees) calc.SetTrigonometricMode(wxECA_DEGREE);
        if (calc.SetFormula( s ))
        {
            double value = calc.Compute();
            if ( calc.GetLastError() == wxECE_NOERROR && std::isfinite( value ) )
                formattokenarray[j] = FormatNumber( value, NoOfDecimals, NoOfDigits );
        }
    }
    // finaly glue the seperate tokens back to one sentence

    sendFormat = formattokenarray[0];
    for (int j=1 ; j < (int)formattokenarray.GetCount(); j++)
    {
        sendFormat.Append(_(","));
        sendFormat.Append( formattokenarray[j] );
    }

    if ( DlgActive )
        plugin-> p_nmeaSendObjectDlg->SetOutputStrTxt(sendFormat);
    else
    {
        // Remember it, to recognize it when OpenCPN sends it back (see SetNMEASentence)
        wxString sent = sendFormat;
        sent.Trim();
        if ( sent.StartsWith( wxT("$") ) )
        {
            SentSentences.Add( StripChecksum( sent ) );
            if ( SentSentences.GetCount() > 20 )
                SentSentences.RemoveAt( 0 );
        }
        plugin->SendNMEASentence(sendFormat);
    }
    //printf("%s\n", sendFormat.ToStdString().c_str());
}

int  nmeaSendObj::ShowModal (wxWindow* parent)
{
    // temp store variables
    wxString temp_FormatString = FormatString;
    SentenceSendMode temp_SendMode = SendMode;
    int temp_RepeatTime = RepeatTime;
    bool temp_UseDegrees = UseDegrees;
    wxString temp_Title = Title;
    bool temp_Enabled = Enabled;

    if( plugin->p_nmeaSendObjectDlg == NULL)
        plugin->p_nmeaSendObjectDlg = new nmeaSendObjectDlg( parent );
    DlgActive = true; // send sentences to dlg insteade of the big wide open.
    plugin->p_nmeaSendObjectDlg->SetSendObjOfThisDlg(this); // tell dlg the object it should use
    int  r = plugin->p_nmeaSendObjectDlg->ShowModal();

    if ( r != wxID_OK ) //return status dlg is not OK set back stored varibles
    {
        SetFormatString(temp_FormatString);
        UseDegrees = temp_UseDegrees;
        Title = temp_Title;
        SetEnabled(temp_Enabled);
        RepeatTime = temp_RepeatTime;
        SetSendMode(temp_SendMode); // also starts or stops the timer
    }
    plugin->p_nmeaSendObjectDlg->Destroy();
    plugin->p_nmeaSendObjectDlg = NULL;
    DlgActive = false;
    return r;
}

void nmeaSendObj::SetSendMode(SentenceSendMode mode)
{
    SendMode = mode;
    if ( SendMode == TIMED )
    {
        if ( p_timer == NULL )
        {
            p_timer = new localTimer();
            p_timer->Create(this);
        }
        p_timer->start(RepeatTime);
    }
    else
        if ( p_timer != NULL )
            p_timer->Stop();
}
void nmeaSendObj::SetEnabled( bool enable )
{
    if ( enable && !Enabled )
    {
        // Don't start with data from before it was disabled
        ReceivedSentencesMap.clear();
        NeededSentencesMinusReceived = NeededSentences;
    }
    Enabled = enable;
}

void nmeaSendObj::SetRepeatTime( int rtime)
{
    RepeatTime = rtime;
    if ( p_timer != NULL && SendMode == TIMED )
        p_timer->start(RepeatTime);
}

//*******************************************************************************************
localTimer::localTimer():wxTimer()
{
}
void localTimer::Create( nmeaSendObj* theObject )
{
    theNmeaSendObj = theObject;
}

localTimer::~localTimer()
{
}

void localTimer::Notify()
{
    theNmeaSendObj->ComputeOutputSentence();
}

void localTimer::start(int seconds)
{
    wxTimer::Start( seconds * 1000 );
}


//*******************************************************************************************

IMPLEMENT_DYNAMIC_CLASS( PreferenceDlg, wxDialog )


BEGIN_EVENT_TABLE( PreferenceDlg, wxDialog )

    EVT_CHECKBOX( ID_CHECKBOX, PreferenceDlg::OnCheckboxClick )
    EVT_BUTTON( ID_BUTTON_NEW, PreferenceDlg::OnButtonNewClick )
    EVT_BUTTON( ID_BUTTON_EDIT, PreferenceDlg::OnButtonEditClick )
    EVT_BUTTON( ID_BUTTON_DEL, PreferenceDlg::OnButtonDelClick )
    EVT_BUTTON( ID_BUTTON_OK, PreferenceDlg::OnButtonOkClick )
    EVT_LIST_ITEM_SELECTED( ID_LISTCTRL, PreferenceDlg::OnListViewSelected )
#ifdef LIST_HAS_CHECKBOXES
    EVT_LIST_ITEM_CHECKED( ID_LISTCTRL, PreferenceDlg::OnListViewChecked )
    EVT_LIST_ITEM_UNCHECKED( ID_LISTCTRL, PreferenceDlg::OnListViewChecked )
#endif

END_EVENT_TABLE()


PreferenceDlg::PreferenceDlg()
{
    Init();
}

PreferenceDlg::PreferenceDlg( NmeaConverter_pi* plugin, wxWindow* parent, wxWindowID id, const wxString& caption, const wxPoint& pos, const wxSize& size, long style )
{
    Create(parent, id, caption, pos, size, style);
    pi = plugin;
    Init();
    UpdateListCtrFromMap();
}

bool PreferenceDlg::Create( wxWindow* parent, wxWindowID id, const wxString& caption, const wxPoint& pos, const wxSize& size, long style )
{

    SetExtraStyle(wxWS_EX_VALIDATE_RECURSIVELY|wxWS_EX_BLOCK_EVENTS);
    wxDialog::Create( parent, id, caption, pos, size, style );

    CreateControls();
    if (GetSizer())
    {
        GetSizer()->SetSizeHints(this);
    }
#ifdef OWN_TITLE_ROW
    itemListView->SetMinSize(wxSize(30 * GetCharWidth(), 5 * GetCharHeight()));
    AddDialogTitleRow(this, wxSize(90 * GetCharWidth(), 25 * GetCharHeight()));
#endif
    //Centre();
    parentwindow = parent;
    return true;
}

PreferenceDlg::~PreferenceDlg()
{
    pi->prefDlg = NULL;
}

void PreferenceDlg::Init()
{
    itemCheckBoxUseChecksum->SetValue( pi->b_CheckChecksum );
}

void PreferenceDlg::CreateControls()
{
////@begin PreferenceDlg content construction
    PreferenceDlg* itemDialog1 = this;
    updatingList = false;

    wxBoxSizer* itemBoxSizer2 = new wxBoxSizer(wxVERTICAL);
    itemDialog1->SetSizer(itemBoxSizer2);

    itemCheckBoxUseChecksum = new wxCheckBox( itemDialog1, ID_CHECKBOX, _("Block incomming messages with wrong checksum"), wxDefaultPosition, wxDefaultSize, 0 );

    itemBoxSizer2->Add(itemCheckBoxUseChecksum, 0, wxALIGN_CENTER_HORIZONTAL|wxALL, 5);

    itemListView = new wxListView( itemDialog1, ID_LISTCTRL, wxDefaultPosition, wxSize(560, 150), wxLC_REPORT|wxLC_SINGLE_SEL );
    itemBoxSizer2->Add(itemListView, 1, wxGROW|wxALL, 5);
#ifdef LIST_HAS_CHECKBOXES
    // The check box of a formula enables it. Where the list can't show check boxes,
    // the edit dialog still can.
    itemListView->EnableCheckBoxes();
    itemListView->InsertColumn(0, _("On"), wxLIST_FORMAT_LEFT, 60);
#else
    itemListView->InsertColumn(0, wxEmptyString, wxLIST_FORMAT_LEFT, 60);
#endif
    itemListView->InsertColumn(1, _("Title"), wxLIST_FORMAT_LEFT, 150);
    itemListView->InsertColumn(2, _("Formula"), wxLIST_FORMAT_LEFT, 330);

    wxPanel* itemPanel5 = new wxPanel( itemDialog1, ID_PANEL, wxDefaultPosition, wxDefaultSize, wxSUNKEN_BORDER|wxTAB_TRAVERSAL );
    itemPanel5->SetExtraStyle(wxWS_EX_VALIDATE_RECURSIVELY);
    itemBoxSizer2->Add(itemPanel5, 0, wxGROW|wxALL, 5);

    wxBoxSizer* itemBoxSizer6 = new wxBoxSizer(wxHORIZONTAL);
    itemPanel5->SetSizer(itemBoxSizer6);

    wxButton* itemButton7 = new wxButton( itemPanel5, ID_BUTTON_NEW, _("New"), wxDefaultPosition, wxDefaultSize, 0 );
    itemBoxSizer6->Add(itemButton7, 0, wxALIGN_CENTER_VERTICAL|wxALL, 5);

    itemButtonEdit = new wxButton( itemPanel5, ID_BUTTON_EDIT, _("Edit"), wxDefaultPosition, wxDefaultSize, 0 );
    itemBoxSizer6->Add(itemButtonEdit, 0, wxALIGN_CENTER_VERTICAL|wxALL, 5);
    itemButtonEdit->Enable(false);

    itemButtonDel = new wxButton( itemPanel5, ID_BUTTON_DEL, _("Delete"), wxDefaultPosition, wxDefaultSize, 0 );
    itemBoxSizer6->Add(itemButtonDel, 0, wxALIGN_CENTER_VERTICAL|wxALL, 5);
    itemButtonDel->Enable(false);

    wxButton* itemButton10 = new wxButton( itemPanel5, ID_BUTTON_OK, _("OK"), wxDefaultPosition, wxDefaultSize, 0 );
    itemBoxSizer6->Add(itemButton10, 0, wxALIGN_CENTER_VERTICAL|wxALL, 5);

}

void PreferenceDlg::OnCheckboxClick( wxCommandEvent& event )
{
    pi->b_CheckChecksum = itemCheckBoxUseChecksum->GetValue();
    event.Skip();
}
void PreferenceDlg::OnButtonNewClick( wxCommandEvent& event )
{
   //make new object and add it to list so it will receive nmea messages
   nmeaSendObj* newObj = new nmeaSendObj(pi, wxEmptyString);
   int indexno = pi->AddObjectToMap( newObj );

   // if not OK then remove again from list
   if ( newObj->ShowModal( parentwindow) != wxID_OK )
   {
       pi->ObjectMap.erase(indexno);
       delete newObj;
   }
    UpdateListCtrFromMap();
    event.Skip();
}

void PreferenceDlg::OnButtonEditClick( wxCommandEvent& event )
{
    long listi = itemListView->GetFirstSelected();
    if ( listi == -1 )
        return;
    wxString indexstr = itemListView->GetItemText(listi);
    long index;
    if ( !indexstr.ToLong(&index) || pi->ObjectMap.count(index) == 0 )
        return;
    if ( pi->ObjectMap[index]->ShowModal(parentwindow) == wxID_OK )
        UpdateListCtrFromMap();

    event.Skip();
}

void PreferenceDlg::OnButtonDelClick( wxCommandEvent& event )
{
    long listi = itemListView->GetFirstSelected();
    if ( listi == -1 )
        return;
    wxString indexstr = itemListView->GetItemText(listi);
    long index;
    if ( !indexstr.ToLong(&index) || pi->ObjectMap.count(index) == 0 )
        return;
    delete pi->ObjectMap[index];
    pi->ObjectMap.erase(index);

    UpdateListCtrFromMap();
    event.Skip();
}

void PreferenceDlg::OnButtonOkClick( wxCommandEvent& event )
{
    this->EndModal( wxID_OK );
    event.Skip();
}
void PreferenceDlg::OnListViewSelected( wxListEvent& event )
{
    UpdateGUI();
    event.Skip();
}
void PreferenceDlg::OnListViewChecked( wxListEvent& event )
{
    event.Skip();
#ifdef LIST_HAS_CHECKBOXES
    long index;
    if ( updatingList || !itemListView->GetItemText( event.GetIndex() ).ToLong( &index ) )
        return;
    auto object = pi->ObjectMap.find( index );
    if ( object != pi->ObjectMap.end() )
        object->second->SetEnabled( itemListView->IsItemChecked( event.GetIndex() ) );
#endif
}
void PreferenceDlg::UpdateListCtrFromMap()
{
    updatingList = true; // checking items here is not the user's doing
    itemListView->DeleteAllItems();
    for( pi->objit = pi->ObjectMap.begin(); pi->objit != pi->ObjectMap.end(); ++pi->objit )
    {
        long itemIndex = itemListView->InsertItem(0, wxString::Format( wxT("%i"),pi->objit->first ) ); //want this for col. 1
        wxString a = pi->objit->second->GetFormatStr();
        wxString title = pi->objit->second->Title;
#ifndef LIST_HAS_CHECKBOXES
        if ( !pi->objit->second->IsEnabled() )
            title = ( title + " " + _("(off)") ).Trim( false );
#endif
        itemListView->SetItem(itemIndex, 1, title );
        itemListView->SetItem(itemIndex, 2, a );
#ifdef LIST_HAS_CHECKBOXES
        itemListView->CheckItem( itemIndex, pi->objit->second->IsEnabled() );
#endif
    }
    updatingList = false;
    UpdateGUI();
}
void PreferenceDlg::UpdateGUI()
{
    if ( itemListView->GetFocusedItem() != -1 ) //something is selected
    {
        itemButtonEdit->Enable(true);
        itemButtonDel->Enable(true);
    }
    else
    {
        itemButtonEdit->Enable(false);
        itemButtonDel->Enable(false);
    }

}


bool PreferenceDlg::ShowToolTips()
{
    return true;
}

wxBitmap PreferenceDlg::GetBitmapResource( const wxString& name )
{
    wxUnusedVar(name);
    return wxNullBitmap;
}

wxIcon PreferenceDlg::GetIconResource( const wxString& name )
{
    // Icon retrieval
////@begin PreferenceDlg icon retrieval
    wxUnusedVar(name);
    return wxNullIcon;
////@end PreferenceDlg icon retrieval
}

IMPLEMENT_DYNAMIC_CLASS( nmeaSendObjectDlg, wxDialog )

BEGIN_EVENT_TABLE( nmeaSendObjectDlg, wxDialog )

    EVT_RADIOBUTTON( ID_RADIOBUTTON, nmeaSendObjectDlg::OnRadiobuttonSelected )
    EVT_RADIOBUTTON( ID_RADIOBUTTON1, nmeaSendObjectDlg::OnRadioButtonTimeSelected )
    EVT_SPINCTRL( ID_SPINCTRL, nmeaSendObjectDlg::OnSpinctrlUpdated )
    EVT_TEXT( ID_TEXTCTRL, nmeaSendObjectDlg::OnTextctrlTextUpdated )
    EVT_BUTTON( ID_BUTTON_OK1, nmeaSendObjectDlg::OnButtonOkClick )
    EVT_BUTTON( ID_BUTTON_CANCEL, nmeaSendObjectDlg::OnButtonCancelClick )
    EVT_CHECKBOX( ID_CHECKBOXDEG, nmeaSendObjectDlg::OnUseDegreesClick )
    EVT_CHECKBOX( ID_CHECKBOXENABLED, nmeaSendObjectDlg::OnEnabledClick )
    EVT_TEXT( ID_TEXTCTRLTITLE, nmeaSendObjectDlg::OnTitleUpdated )
END_EVENT_TABLE()


/*
 * nmeaSendObjectDlg constructors
 */

nmeaSendObjectDlg::nmeaSendObjectDlg()
{
    Init();
}

nmeaSendObjectDlg::nmeaSendObjectDlg( wxWindow* parent, wxWindowID id, const wxString& caption, const wxPoint& pos, const wxSize& size, long style )
{

    Create(parent, id, caption, pos, size, style);
    Init();
}

bool nmeaSendObjectDlg::Create( wxWindow* parent, wxWindowID id, const wxString& caption, const wxPoint& pos, const wxSize& size, long style )
{
    SetExtraStyle(wxWS_EX_VALIDATE_RECURSIVELY|wxWS_EX_BLOCK_EVENTS);
    wxDialog::Create( parent, id, caption, pos, size, style );

    CreateControls();
#ifndef OWN_TITLE_ROW
    Centre();
#endif
    return true;
}

nmeaSendObjectDlg::~nmeaSendObjectDlg()
{
    // Destroyed after ShowModal() returned, when SendObjOfThisDlg may be deleted already.
    // nmeaSendObj::ShowModal() resets p_nmeaSendObjectDlg.
}

void nmeaSendObjectDlg::Init()
{

}

void nmeaSendObjectDlg::CreateControls()
{
#ifdef OWN_TITLE_ROW
    wxWindow* itemDialog1 = NewScrolledPage( this );
#else
    wxWindow* itemDialog1 = this;
#endif

    wxBoxSizer* itemBoxSizer2 = new wxBoxSizer(wxVERTICAL);

    wxBoxSizer* titleSizer = new wxBoxSizer(wxHORIZONTAL);
    itemBoxSizer2->Add(titleSizer, 0, wxGROW);
    titleSizer->Add(new wxStaticText( itemDialog1, wxID_STATIC, _("Title") ), 0, wxALIGN_CENTER_VERTICAL|wxALL, 5);
    itemTextCtrlTitle = new wxTextCtrl( itemDialog1, ID_TEXTCTRLTITLE );
    itemTextCtrlTitle->SetMaxLength(50);
    titleSizer->Add(itemTextCtrlTitle, 1, wxALIGN_CENTER_VERTICAL|wxALL, 5);
    itemCheckBoxEnabled = new wxCheckBox( itemDialog1, ID_CHECKBOXENABLED, _("Enabled") );
    titleSizer->Add(itemCheckBoxEnabled, 0, wxALIGN_CENTER_VERTICAL|wxALL, 5);

    itemRadioButtonVal = new wxRadioButton( itemDialog1, ID_RADIOBUTTON, _("Send after update all variables"), wxDefaultPosition, wxDefaultSize, wxRB_GROUP );
    itemRadioButtonVal->SetValue(true);
    itemBoxSizer2->Add(itemRadioButtonVal, 0, wxALIGN_LEFT|wxALL, 5);

    wxFlexGridSizer* itemFlexGridSizer4 = new wxFlexGridSizer(0, 3, 0, 0);
    itemBoxSizer2->Add(itemFlexGridSizer4, 0, wxALIGN_LEFT|wxALL, 0);

    itemRadioButtonTime = new wxRadioButton( itemDialog1, ID_RADIOBUTTON1, _("Send every  "), wxDefaultPosition, wxDefaultSize, 0 );
    itemRadioButtonTime->SetValue(false);
    itemFlexGridSizer4->Add(itemRadioButtonTime, 0, wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL|wxALL, 5);

    // Default size: at high DPI the arrows alone took up a fixed width of 40 pixels
    itemSpinCtrl = new wxSpinCtrl( itemDialog1, ID_SPINCTRL, wxT("1"), wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 1, 100, 1 );
    itemSpinCtrl->Enable(false);
    itemFlexGridSizer4->Add(itemSpinCtrl, 0, wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL|wxALL, 5);

    wxStaticText* itemStaticText1 = new wxStaticText( itemDialog1, wxID_STATIC, _("seconds."), wxDefaultPosition, wxDefaultSize, 0 );
    itemFlexGridSizer4->Add(itemStaticText1, 0, wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL|wxALL, 5);

    itemCheckBoxUseDegrees = new wxCheckBox( itemDialog1, ID_CHECKBOXDEG, _("Calculate using degrees"), wxDefaultPosition, wxDefaultSize, 0 );
    itemBoxSizer2->Add(itemCheckBoxUseDegrees, 0, wxALIGN_CENTER_HORIZONTAL|wxALL, 5);

    itemStaticTextSendString = new wxStaticText( itemDialog1, wxID_STATIC, _("Output sentence comes here;-)"), wxPoint(5, 60), wxSize(300, -1), 0 );
    itemStaticTextSendString->SetForegroundColour(wxColour(0, 0, 255));
 //   itemStaticTextSendString->SetFont(wxFont(11, , wxFONTSTYLE_NORMAL, wxFONTWEIGHT_BOLD, false, wxT("Sans")));
    itemBoxSizer2->Add(itemStaticTextSendString, 0, wxGROW|wxALL, 5);

    itemTextCtrlFormatStrCtr = new wxTextCtrl( itemDialog1, ID_TEXTCTRL, wxEmptyString, wxPoint(5, 80), wxSize(300, 75), wxTE_MULTILINE|wxTE_WORDWRAP );
    itemBoxSizer2->Add(itemTextCtrlFormatStrCtr, 0, wxGROW|wxALL, 5);

    wxStdDialogButtonSizer* itemStdDialogButtonSizer1 = new wxStdDialogButtonSizer;

    wxButton* itemButton11 = new wxButton( this, wxID_OK, _("&OK"), wxDefaultPosition, wxDefaultSize, 0 );
    itemStdDialogButtonSizer1->AddButton(itemButton11);

    wxButton* itemButton12 = new wxButton( this, wxID_CANCEL, _("&Cancel"), wxDefaultPosition, wxDefaultSize, 0 );
    itemStdDialogButtonSizer1->AddButton(itemButton12);

    itemStdDialogButtonSizer1->Realize();
#ifdef OWN_TITLE_ROW
    itemDialog1->SetSizer(itemBoxSizer2);
    AddDialogPage(this, itemDialog1, itemStdDialogButtonSizer1);
#else
    itemBoxSizer2->Add(itemStdDialogButtonSizer1, 0, wxALIGN_RIGHT|wxALL, 5);
    itemDialog1->SetSizer(itemBoxSizer2);
    itemBoxSizer2->Fit(this);
#endif
}

void nmeaSendObjectDlg::SetSendObjOfThisDlg( nmeaSendObj* object)
{
    SendObjOfThisDlg = object;
    itemTextCtrlFormatStrCtr->SetValue( SendObjOfThisDlg->GetFormatStr() );
    if ( SendObjOfThisDlg->GetSendMode() == ALLVAL )
    {
        itemRadioButtonVal->SetValue(true);
        itemRadioButtonTime->SetValue(false);
        itemSpinCtrl->Enable(false);
    }
    else
    {
        itemRadioButtonVal->SetValue(false);
        itemRadioButtonTime->SetValue(true);
        itemSpinCtrl->Enable(true);
    }
    itemSpinCtrl->SetValue( SendObjOfThisDlg->GetRepeatTime() );
    itemCheckBoxUseDegrees->SetValue( SendObjOfThisDlg->UseDegrees );
    itemCheckBoxEnabled->SetValue( SendObjOfThisDlg->IsEnabled() );
    itemTextCtrlTitle->ChangeValue( SendObjOfThisDlg->Title );
}

void nmeaSendObjectDlg::SetOutputStrTxt(wxString str)
{
    itemStaticTextSendString->SetLabel( str );
}

void nmeaSendObjectDlg::OnRadiobuttonSelected( wxCommandEvent& event )
{
    itemSpinCtrl->Enable( itemRadioButtonTime->GetValue() );
    SendObjOfThisDlg->SetSendMode( ALLVAL );
    event.Skip();
}

void nmeaSendObjectDlg::OnRadioButtonTimeSelected( wxCommandEvent& event )
{
    itemSpinCtrl->Enable( itemRadioButtonTime->GetValue() );
    SendObjOfThisDlg->SetSendMode( TIMED );
    event.Skip();
}

void nmeaSendObjectDlg::OnSpinctrlUpdated( wxSpinEvent& event )
{
    SendObjOfThisDlg->SetRepeatTime( itemSpinCtrl->GetValue() );
    event.Skip();
}

void nmeaSendObjectDlg::OnTextctrlTextUpdated( wxCommandEvent& event )
{
    SendObjOfThisDlg->SetFormatString( itemTextCtrlFormatStrCtr->GetValue() );
    event.Skip();
}

void nmeaSendObjectDlg::OnButtonOkClick( wxCommandEvent& event )
{
    this->EndModal( wxID_OK );
    event.Skip();
}

void nmeaSendObjectDlg::OnButtonCancelClick( wxCommandEvent& event )
{
    this->EndModal( wxID_CANCEL );
    event.Skip();
}
void nmeaSendObjectDlg::OnUseDegreesClick ( wxCommandEvent& event )
{
    SendObjOfThisDlg->UseDegrees = itemCheckBoxUseDegrees->GetValue();
}

void nmeaSendObjectDlg::OnEnabledClick( wxCommandEvent& event )
{
    SendObjOfThisDlg->SetEnabled( itemCheckBoxEnabled->GetValue() );
    event.Skip();
}

void nmeaSendObjectDlg::OnTitleUpdated( wxCommandEvent& event )
{
    SendObjOfThisDlg->Title = itemTextCtrlTitle->GetValue();
    event.Skip();
}

bool nmeaSendObjectDlg::ShowToolTips()
{
    return true;
}

;
