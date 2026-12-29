#include "MainFrame.h"
#include "ToolsDialog.h"
#include "../Timer.h"
#include <wx/clipbrd.h>
#include <wx/datetime.h>
#include <wx/filedlg.h>
#include <wx/filename.h>
#include <wx/utils.h>
#include <wx/statline.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

namespace
{

    enum
    {
        ID_LOAD_PATTERNS = wxID_HIGHEST + 1,
        ID_SAVE_PATTERNS,
        ID_CHOOSE_OUTPUT,
        ID_TOOL_KEYPAIR,
        ID_TOOL_INSPECT,
        ID_TOOL_RECONSTRUCT,
        ID_HELP_DIFFICULTY,
        ID_START_SEARCH,
        ID_STOP_SEARCH,
        ID_OPEN_OUTPUT,
        ID_PATTERN_INPUT,
        ID_CPU_THREAD_SPIN,
        ID_CASE_INSENSITIVE,
        ID_MASK_KEYS,
        ID_COPY_ADDRESS,
        ID_COPY_WIF,
        ID_COPY_HEX,
        ID_CLEAR_RESULTS,
        ID_RESULTS_LIST,
        ID_CLEAR_LOG,
        ID_ADD_PATTERN,
        ID_REMOVE_PATTERN,
        ID_CLEAR_PATTERNS,
        ID_IMPORT_PATTERN_BUTTON,
        ID_EXPORT_PATTERN_BUTTON,
        ID_BROWSE_OUTPUT_BUTTON,
        ID_SAVE_OUTPUT_CHECK,
        ID_USE_GPU_CHECK,
        ID_TARGET_SPIN
    };

    wxString FormatBig(double val)
    {
        if (val <= 0.0 ||!std::isfinite(val))
        {
            return "-";
        }

        if (val >= 1e12)
        {
            return wxString::Format("%.2f T", val / 1e12);
        }

        if (val >= 1e9)
        {
            return wxString::Format("%.2f B", val / 1e9);
        }

        if (val >= 1e6)
        {
            return wxString::Format("%.2f M", val / 1e6);
        }

        if (val >= 1e3)
        {
            return wxString::Format("%.2f K", val / 1e3);
        }

        return wxString::Format("%.0f", val);
    }

    int CountFixedChars(const std::string& pat)
    {
        if (pat.empty())
        {
            return 0;
        }

        size_t start = 0;
        if (pat.rfind("bc1q", 0) == 0 || pat.rfind("BC1Q", 0) == 0)
        {
            start = 4;
        }
        else if (pat[0] == '1' || pat[0] == '3')
        {
            start = 1;
        }

        int fixed = 0;
        for (size_t i = start; i < pat.size(); i++)
        {
            char c = pat[i];
            if (c != '*' && c != '?' && c != 92)
            {
                fixed++;
            }
        }

        return fixed;
    }

    std::string SanitizePattern(const std::string& raw)
    {
        std::string out;
        for (char c : raw)
        {
            if (c != 92 && !std::isspace((unsigned char) c))
            {
                out += c;
            }
        }

        if (out.size() >= 4)
        {
            std::string lower4 = out.substr(0, 4);
            std::transform(lower4.begin(), lower4.end(), lower4.begin(),::tolower);
            if (lower4 == "bc1q")
            {
                std::transform(out.begin(), out.end(), out.begin(),::tolower);
            }
        }

        return out;
    }

    void CopyString(wxWindow* parent, const wxString& value, const wxString& label)
    {
        if (value.IsEmpty())
        {
            return;
        }

        if (wxTheClipboard->Open())
        {
            wxTheClipboard->SetData(new wxTextDataObject(value));
            wxTheClipboard->Close();
        }
        else
        {
            wxMessageBox("Failed to copy " + label + " to clipboard.",
                         "Clipboard Error", wxOK | wxICON_ERROR, parent);
        }
    }

} // namespace

wxBEGIN_EVENT_TABLE(MainFrame, wxFrame)
EVT_CLOSE(MainFrame::OnClose)
EVT_BUTTON(ID_START_SEARCH, MainFrame::OnStartSearch)
EVT_BUTTON(ID_STOP_SEARCH, MainFrame::OnStopSearch)
EVT_BUTTON(ID_OPEN_OUTPUT, MainFrame::OnOpenOutputFile)
EVT_MENU(ID_LOAD_PATTERNS, MainFrame::OnImportPatterns)
EVT_MENU(ID_SAVE_PATTERNS, MainFrame::OnExportPatterns)
EVT_MENU(ID_CHOOSE_OUTPUT, MainFrame::OnBrowseOutput)
EVT_MENU(wxID_EXIT, MainFrame::OnExit)
EVT_MENU(ID_TOOL_KEYPAIR, MainFrame::OnOpenKeyPairTool)
EVT_MENU(ID_TOOL_INSPECT, MainFrame::OnOpenInspectorTool)
EVT_MENU(ID_TOOL_RECONSTRUCT, MainFrame::OnOpenReconstructTool)
EVT_MENU(ID_HELP_DIFFICULTY, MainFrame::OnOpenDifficultyGuide)
EVT_MENU(wxID_ABOUT, MainFrame::OnAbout)
EVT_TEXT(ID_PATTERN_INPUT, MainFrame::OnPatternInputChanged)
EVT_TEXT_ENTER(ID_PATTERN_INPUT, MainFrame::OnAddPattern)
EVT_CHECKBOX(ID_CASE_INSENSITIVE, MainFrame::OnCaseInsensitiveChanged)
EVT_SPINCTRL(ID_CPU_THREAD_SPIN, MainFrame::OnCpuThreadsChanged)
EVT_CHECKBOX(ID_MASK_KEYS, MainFrame::OnToggleMaskKeys)
EVT_BUTTON(ID_COPY_ADDRESS, MainFrame::OnCopySelectedAddress)
EVT_BUTTON(ID_COPY_WIF, MainFrame::OnCopySelectedWif)
EVT_BUTTON(ID_COPY_HEX, MainFrame::OnCopySelectedHex)
EVT_BUTTON(ID_CLEAR_RESULTS, MainFrame::OnClearResults)
EVT_LIST_ITEM_ACTIVATED(ID_RESULTS_LIST, MainFrame::OnResultActivated)
EVT_BUTTON(ID_CLEAR_LOG, MainFrame::OnClearLog)
EVT_BUTTON(ID_ADD_PATTERN, MainFrame::OnAddPattern)
EVT_BUTTON(ID_REMOVE_PATTERN, MainFrame::OnRemovePattern)
EVT_BUTTON(ID_CLEAR_PATTERNS, MainFrame::OnClearPatterns)
EVT_BUTTON(ID_IMPORT_PATTERN_BUTTON, MainFrame::OnImportPatterns)
EVT_BUTTON(ID_EXPORT_PATTERN_BUTTON, MainFrame::OnExportPatterns)
EVT_BUTTON(ID_BROWSE_OUTPUT_BUTTON, MainFrame::OnBrowseOutput)
EVT_CHECKBOX(ID_SAVE_OUTPUT_CHECK, MainFrame::OnToggleSaveOutput)
EVT_CHECKBOX(ID_USE_GPU_CHECK, MainFrame::OnToggleGpu)
EVT_SPINCTRL(ID_TARGET_SPIN, MainFrame::OnTargetChanged)
wxEND_EVENT_TABLE()

// ----------------------------------------------------------------------------
// MainFrame
// ----------------------------------------------------------------------------

MainFrame::MainFrame(Secp256K1* secp)
: wxFrame(nullptr, wxID_ANY, "VanitySearch - Bech32 Wildcard & Multi-Pattern Studio",
          wxDefaultPosition, wxSize(1220, 760)),
    m_secp(secp)
{

    BuildMenuBar();
    CreateStatusBar(3);
    int widths[3] = {-2, -1, -2};
    SetStatusWidths(3, widths);

    BuildLayout();
    SetMinSize(wxSize(960, 620));
    Centre();

    // Auto-load patterns.txt if present in current directory
    if (wxFileExists("patterns.txt"))
    {
        LoadPatternsFromFile("patterns.txt", true);
        AppendLog("Loaded default patterns from patterns.txt");
    }

    UpdateValidationHint();
    UpdateUiRunningState(false);
    UpdateStatusBarMode();
    SetStatusText("Ready", 0);
    SetStatusText("Output: found.txt", 2);

#ifdef WITHGPU
    AppendLog("Build mode: CUDA GPU enabled.");
#else
    AppendLog("Build mode: CPU-only (rebuild with gpu=1 CCAP=61 for CUDA acceleration).");
#endif
}

MainFrame::~MainFrame()
{
    JoinWorker();
}

void MainFrame::BuildMenuBar()
{
    wxMenuBar* mb = new wxMenuBar();

    wxMenu* fileMenu = new wxMenu();
    fileMenu->Append(ID_LOAD_PATTERNS, "&Import Patterns...\tCtrl+O",
        "Load search patterns from a text file");
    fileMenu->Append(ID_SAVE_PATTERNS, "&Export Patterns...\tCtrl+S",
        "Save search patterns to a text file");
    fileMenu->Append(ID_CHOOSE_OUTPUT, "Choose &Output File...",
        "Choose file to save found addresses and keys");
    fileMenu->AppendSeparator();
    fileMenu->Append(wxID_EXIT, "E&xit\tCtrl+Q");
    mb->Append(fileMenu, "&File");

    wxMenu* toolsMenu = new wxMenu();
    toolsMenu->Append(ID_TOOL_KEYPAIR, "&Key Pair Generator (-kp)...");
    toolsMenu->Append(ID_TOOL_INSPECT, "Key / Address &Inspector (-cp / -ca)...");
    toolsMenu->Append(ID_TOOL_RECONSTRUCT, "&Split-Key Reconstructor (-rp)...");
    mb->Append(toolsMenu, "&Tools");

    wxMenu* helpMenu = new wxMenu();
    helpMenu->Append(ID_HELP_DIFFICULTY, "Bech32 Rules && &Difficulty Estimator...\tF1");
    helpMenu->AppendSeparator();
    helpMenu->Append(wxID_ABOUT, "&About VanitySearch GUI");
    mb->Append(helpMenu, "&Help");

    SetMenuBar(mb);

}

void MainFrame::OnExit(wxCommandEvent&)
{
    Close();
}

void MainFrame::OnOpenKeyPairTool(wxCommandEvent&)
{
    ToolsDialog(this, m_secp, 0).ShowModal();
}

void MainFrame::OnOpenInspectorTool(wxCommandEvent&)
{
    ToolsDialog(this, m_secp, 1).ShowModal();
}

void MainFrame::OnOpenReconstructTool(wxCommandEvent&)
{
    ToolsDialog(this, m_secp, 2).ShowModal();
}

void MainFrame::BuildLayout()
{
    wxPanel* rootPanel = new wxPanel(this);
    wxBoxSizer* rootSizer = new wxBoxSizer(wxVERTICAL);

    // Top telemetry & action header
    rootSizer->Add(BuildTelemetryHeader(rootPanel), 0, wxEXPAND | wxALL, 10);

    // Main resizable split area
    wxSplitterWindow* splitter = new wxSplitterWindow(
        rootPanel, wxID_ANY, wxDefaultPosition, wxDefaultSize,
        wxSP_LIVE_UPDATE | wxSP_3DSASH);
    splitter->SetMinimumPaneSize(340);

    wxPanel* leftPanel = BuildLeftConfigPanel(splitter);
    wxPanel* rightPanel = BuildRightResultsPanel(splitter);
    splitter->SplitVertically(leftPanel, rightPanel, 450);

    rootSizer->Add(splitter, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);
    rootPanel->SetSizer(rootSizer);
}

wxPanel* MainFrame::MakeKpiCard(
    wxWindow* parent,
    const wxString& title,
    wxStaticText*&valueOut,
    wxStaticText*&subOut)
{
    wxPanel* card = new wxPanel(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_SIMPLE);
    wxBoxSizer* s = new wxBoxSizer(wxVERTICAL);

    wxStaticText* titleLbl = new wxStaticText(card, wxID_ANY, title);
    wxFont smallFont = titleLbl->GetFont().Smaller();
    titleLbl->SetFont(smallFont);
    titleLbl->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));

    valueOut = new wxStaticText(card, wxID_ANY, "-");
    wxFont valFont = valueOut->GetFont();
    valFont.SetPointSize(valFont.GetPointSize() + 5);
    valFont.MakeBold();
    valueOut->SetFont(valFont);

    subOut = new wxStaticText(card, wxID_ANY, " ");
    subOut->SetFont(smallFont);
    subOut->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));

    s->Add(titleLbl, 0, wxLEFT | wxRIGHT | wxTOP, 8);
    s->Add(valueOut, 0, wxLEFT | wxRIGHT | wxTOP, 2);
    s->Add(subOut, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    card->SetSizer(s);
    return card;
}

wxPanel* MainFrame::BuildTelemetryHeader(wxWindow* parent)
{
    wxPanel* header = new wxPanel(parent);
    wxBoxSizer* outer = new wxBoxSizer(wxVERTICAL);

    wxBoxSizer* topRow = new wxBoxSizer(wxHORIZONTAL);

    wxBoxSizer* cards = new wxBoxSizer(wxHORIZONTAL);
    cards->Add(MakeKpiCard(header, "SPEED", m_kpiSpeed, m_kpiSpeedSub), 1, wxEXPAND | wxRIGHT, 8);
    cards->Add(MakeKpiCard(header, "TOTAL SCANNED", m_kpiTotal, m_kpiTotalSub), 1, wxEXPAND | wxRIGHT,
        8);
    cards->Add(MakeKpiCard(header, "ELAPSED / ETA", m_kpiTime, m_kpiTimeSub), 1, wxEXPAND | wxRIGHT, 8);
    cards->Add(MakeKpiCard(header, "FOUND / TARGET", m_kpiFound, m_kpiFoundSub), 1, wxEXPAND | wxRIGHT,
        12);
    topRow->Add(cards, 1, wxEXPAND);

    // Action buttons
    wxBoxSizer* actions = new wxBoxSizer(wxVERTICAL);
    m_startBtn = new wxButton(header, ID_START_SEARCH, "Start Search", wxDefaultPosition,
        wxSize(145, 36));
    wxFont btnFont = m_startBtn->GetFont().Bold();
    m_startBtn->SetFont(btnFont);
    m_startBtn->SetBackgroundColour(wxColour(40, 125, 70));
    m_startBtn->SetForegroundColour(*wxWHITE);

    wxBoxSizer* subBtns = new wxBoxSizer(wxHORIZONTAL);
    m_stopBtn = new wxButton(header, ID_STOP_SEARCH, "Stop", wxDefaultPosition, wxSize(70, 28));
    m_openOutBtn = new wxButton(header, ID_OPEN_OUTPUT, "Results", wxDefaultPosition, wxSize(70, 28));
    subBtns->Add(m_stopBtn, 1, wxEXPAND | wxRIGHT, 5);
    subBtns->Add(m_openOutBtn, 1, wxEXPAND);

    actions->Add(m_startBtn, 0, wxEXPAND | wxBOTTOM, 6);
    actions->Add(subBtns, 0, wxEXPAND);
    topRow->Add(actions, 0, wxALIGN_CENTER_VERTICAL);

    outer->Add(topRow, 0, wxEXPAND);

    m_progressGauge = new wxGauge(header, wxID_ANY, 100, wxDefaultPosition, wxSize(-1, 8));
    outer->Add(m_progressGauge, 0, wxEXPAND | wxTOP, 8);

    header->SetSizer(outer);

    m_kpiSpeed->SetLabel("0.00 Mkey/s");
    m_kpiSpeedSub->SetLabel("Idle");
    m_kpiTotal->SetLabel("2^0.00");
    m_kpiTotalSub->SetLabel("0 keys");
    m_kpiTime->SetLabel("0.0s");
    m_kpiTimeSub->SetLabel("ETA: -");
    m_kpiFound->SetLabel("0 / 0");
    m_kpiFoundSub->SetLabel("No active search");

    return header;
}

wxPanel* MainFrame::BuildLeftConfigPanel(wxWindow* parent)
{
    wxPanel* panel = new wxPanel(parent);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

    wxNotebook* leftNb = new wxNotebook(panel, wxID_ANY);

    // --- Tab 1: Search & Patterns ---
    wxPanel* searchTab = new wxPanel(leftNb);
    wxBoxSizer* sSizer = new wxBoxSizer(wxVERTICAL);

    wxStaticBoxSizer* patBox = new wxStaticBoxSizer(wxVERTICAL, searchTab, "Target Patterns");
    wxWindow* patParent = patBox->GetStaticBox();

    wxBoxSizer* addRow = new wxBoxSizer(wxHORIZONTAL);
    m_patternInput = new wxTextCtrl(patParent, ID_PATTERN_INPUT, wxEmptyString,
                                    wxDefaultPosition, wxDefaultSize, wxTE_PROCESS_ENTER);
    m_patternInput->SetHint("e.g. bc1q*puppy or bc1qpuppy*pup or 1Love");
    wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    m_patternInput->SetFont(mono);
    m_addPatBtn = new wxButton(patParent, ID_ADD_PATTERN, "Add");
    addRow->Add(m_patternInput, 1, wxEXPAND | wxRIGHT, 6);
    addRow->Add(m_addPatBtn, 0);
    patBox->Add(addRow, 0, wxEXPAND | wxALL, 6);

    m_validationHint = new wxStaticText(patParent, wxID_ANY, " ");
    wxFont hintFont = m_validationHint->GetFont().Smaller();
    m_validationHint->SetFont(hintFont);
    patBox->Add(m_validationHint, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    m_patternList = new wxListCtrl(patParent, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                   wxLC_REPORT | wxLC_HRULES);
    m_patternList->AppendColumn("Pattern", wxLIST_FORMAT_LEFT, 165);
    m_patternList->AppendColumn("Fixed", wxLIST_FORMAT_RIGHT, 48);
    m_patternList->AppendColumn("Found", wxLIST_FORMAT_CENTER, 62);
    m_patternList->AppendColumn("Diff", wxLIST_FORMAT_RIGHT, 68);
    m_patternList->AppendColumn("Status", wxLIST_FORMAT_LEFT, 72);
    patBox->Add(m_patternList, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    wxBoxSizer* patBtns = new wxBoxSizer(wxHORIZONTAL);
    m_importPatBtn = new wxButton(patParent, ID_IMPORT_PATTERN_BUTTON, "Import...");
    m_exportPatBtn = new wxButton(patParent, ID_EXPORT_PATTERN_BUTTON, "Export...");
    m_removePatBtn = new wxButton(patParent, ID_REMOVE_PATTERN, "Remove");
    m_clearPatBtn = new wxButton(patParent, ID_CLEAR_PATTERNS, "Clear");
    patBtns->Add(m_importPatBtn, 1, wxEXPAND | wxRIGHT, 4);
    patBtns->Add(m_exportPatBtn, 1, wxEXPAND | wxRIGHT, 4);
    patBtns->Add(m_removePatBtn, 1, wxEXPAND | wxRIGHT, 4);
    patBtns->Add(m_clearPatBtn, 1, wxEXPAND);
    patBox->Add(patBtns, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    sSizer->Add(patBox, 1, wxEXPAND | wxALL, 6);

    // Search Options box
    wxStaticBoxSizer* optBox = new wxStaticBoxSizer(wxVERTICAL, searchTab, "Search Options");
    wxWindow* optParent = optBox->GetStaticBox();

    wxFlexGridSizer* optGrid = new wxFlexGridSizer(2, 6, 8);
    optGrid->AddGrowableCol(1, 1);

    optGrid->Add(new wxStaticText(optParent, wxID_ANY, "Address Mode:"), 0, wxALIGN_CENTER_VERTICAL);
    wxArrayString modes;
    modes.Add("Compressed (default)");
    modes.Add("Uncompressed (-u)");
    modes.Add("Both (-b)");
    m_addrModeChoice = new wxChoice(optParent, wxID_ANY, wxDefaultPosition, wxDefaultSize, modes);
    m_addrModeChoice->SetSelection(0);
    optGrid->Add(m_addrModeChoice, 1, wxEXPAND);

    optGrid->Add(new wxStaticText(optParent, wxID_ANY, "Target per Pattern (-n):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_targetSpin = new wxSpinCtrl(optParent, ID_TARGET_SPIN, "4", wxDefaultPosition, wxDefaultSize,
                                  wxSP_ARROW_KEYS, 1, 10000, 4);
    optGrid->Add(m_targetSpin, 1, wxEXPAND);

    optBox->Add(optGrid, 0, wxEXPAND | wxALL, 6);

    m_stopWhenFoundChk = new wxCheckBox(optParent, wxID_ANY,
        "Stop when all targets are reached (-stop)");
    m_stopWhenFoundChk->SetValue(true);
    optBox->Add(m_stopWhenFoundChk, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    m_caseInsensitiveChk = new wxCheckBox(optParent, ID_CASE_INSENSITIVE,
        "Case-insensitive search (-c, Base58 only)");
    m_caseInsensitiveChk->SetValue(false);
    optBox->Add(m_caseInsensitiveChk, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    m_saveOutputChk = new wxCheckBox(optParent, ID_SAVE_OUTPUT_CHECK,
        "Save matches to file (-o, recommended)");
    m_saveOutputChk->SetValue(true);
    optBox->Add(m_saveOutputChk, 0, wxLEFT | wxRIGHT | wxBOTTOM, 4);

    wxBoxSizer* outRow = new wxBoxSizer(wxHORIZONTAL);
    m_outputFileCtrl = new wxTextCtrl(optParent, wxID_ANY, "found.txt");
    m_browseOutBtn = new wxButton(optParent, ID_BROWSE_OUTPUT_BUTTON, "Browse...");
    outRow->Add(m_outputFileCtrl, 1, wxEXPAND | wxRIGHT, 6);
    outRow->Add(m_browseOutBtn, 0);
    optBox->Add(outRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    sSizer->Add(optBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    searchTab->SetSizer(sSizer);
    leftNb->AddPage(searchTab, "Search & Patterns");

    // --- Tab 2: Compute & Advanced ---
    wxPanel* advTab = new wxPanel(leftNb);
    wxBoxSizer* aSizer = new wxBoxSizer(wxVERTICAL);

    wxStaticBoxSizer* hwBox = new wxStaticBoxSizer(wxVERTICAL, advTab, "Compute Hardware");
    wxWindow* hwParent = hwBox->GetStaticBox();

    m_useGpuChk = new wxCheckBox(hwParent, ID_USE_GPU_CHECK, "Enable CUDA GPU Acceleration (-gpu)");
#ifdef WITHGPU
    m_useGpuChk->SetValue(true);
#else
    m_useGpuChk->SetValue(false);
    m_useGpuChk->SetLabel("Enable CUDA GPU (-gpu) - CPU-only build");
    m_useGpuChk->Enable(false);
#endif
    hwBox->Add(m_useGpuChk, 0, wxALL, 6);

    wxFlexGridSizer* hwGrid = new wxFlexGridSizer(2, 6, 8);
    hwGrid->AddGrowableCol(1, 1);

    int defaultCores = Timer::getCoreNumber();
    if (defaultCores < 1)
    {
        defaultCores = 1;
    }
#ifdef WITHGPU
    int defaultThreads = 0; // Pure GPU mode by default when GPU is compiled in
#else
    int defaultThreads = defaultCores;
#endif

    hwGrid->Add(new wxStaticText(hwParent, wxID_ANY, "CPU Threads (-t, 0 = Pure GPU):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_cpuThreadSpin = new wxSpinCtrl(hwParent, ID_CPU_THREAD_SPIN,
        wxString::Format("%d", defaultThreads),
        wxDefaultPosition, wxDefaultSize, wxSP_ARROW_KEYS, 0, 256, defaultThreads);
    hwGrid->Add(m_cpuThreadSpin, 1, wxEXPAND);

    hwGrid->Add(new wxStaticText(hwParent, wxID_ANY, "GPU IDs (-gpuId):"), 0, wxALIGN_CENTER_VERTICAL);
    m_gpuIdCtrl = new wxTextCtrl(hwParent, wxID_ANY, "0");
    m_gpuIdCtrl->SetHint("e.g. 0 or 0,1");
    hwGrid->Add(m_gpuIdCtrl, 1, wxEXPAND);

    hwGrid->Add(new wxStaticText(hwParent, wxID_ANY, "Grid Size (-g, blank = auto):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_gridSizeCtrl = new wxTextCtrl(hwParent, wxID_ANY, wxEmptyString);
    m_gridSizeCtrl->SetHint("e.g. 40,128");
    hwGrid->Add(m_gridSizeCtrl, 1, wxEXPAND);

    hwGrid->Add(new wxStaticText(hwParent, wxID_ANY, "Max Found per Launch (-m):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_maxFoundSpin = new wxSpinCtrl(hwParent, wxID_ANY, "65536", wxDefaultPosition, wxDefaultSize,
                                    wxSP_ARROW_KEYS, 1, 10000000, 65536);
    hwGrid->Add(m_maxFoundSpin, 1, wxEXPAND);

    hwBox->Add(hwGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    m_useSseChk = new wxCheckBox(hwParent, wxID_ANY, "Use SSE hash acceleration on CPU");
    m_useSseChk->SetValue(true);
    hwBox->Add(m_useSseChk, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    aSizer->Add(hwBox, 0, wxEXPAND | wxALL, 6);

    wxStaticBoxSizer* secBox = new wxStaticBoxSizer(wxVERTICAL, advTab, "Seed & Split-Key");
    wxWindow* secParent = secBox->GetStaticBox();

    wxFlexGridSizer* secGrid = new wxFlexGridSizer(2, 6, 8);
    secGrid->AddGrowableCol(1, 1);

    secGrid->Add(new wxStaticText(secParent, wxID_ANY, "Rekey Interval (-r, MKeys, 0 = off):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_rekeySpin = new wxSpinCtrl(secParent, wxID_ANY, "0", wxDefaultPosition, wxDefaultSize,
                                 wxSP_ARROW_KEYS, 0, 1000000, 0);
    secGrid->Add(m_rekeySpin, 1, wxEXPAND);

    secGrid->Add(new wxStaticText(secParent, wxID_ANY, "Custom Seed (-s, blank = random):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_seedCtrl = new wxTextCtrl(secParent, wxID_ANY, wxEmptyString);
    secGrid->Add(m_seedCtrl, 1, wxEXPAND);

    secGrid->Add(new wxStaticText(secParent, wxID_ANY, "Start Public Key (-sp, optional):"), 0,
        wxALIGN_CENTER_VERTICAL);
    m_startPubKeyCtrl = new wxTextCtrl(secParent, wxID_ANY, wxEmptyString);
    m_startPubKeyCtrl->SetFont(mono);
    secGrid->Add(m_startPubKeyCtrl, 1, wxEXPAND);

    secBox->Add(secGrid, 0, wxEXPAND | wxALL, 6);

    m_paranoiacChk = new wxCheckBox(secParent, wxID_ANY,
        "Paranoiac seed (-ps: mix custom seed with CSPRNG)");
    m_paranoiacChk->SetValue(false);
    secBox->Add(m_paranoiacChk, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    aSizer->Add(secBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);
    aSizer->Add(new wxStaticText(advTab, wxID_ANY,
                                 "Tip: Use -t 0 when running on GPU to keep your CPU completely free."),
        0, wxLEFT | wxRIGHT | wxTOP, 8);

    advTab->SetSizer(aSizer);
    leftNb->AddPage(advTab, "Compute & Advanced");

    sizer->Add(leftNb, 1, wxEXPAND);
    panel->SetSizer(sizer);

    // Control events are declared in the MainFrame event table.

    // Sync GPU-dependent field enabled states
    wxCommandEvent dummy;
    OnToggleGpu(dummy);

    return panel;
}

void MainFrame::OnCpuThreadsChanged(wxSpinEvent&)
{
    UpdateStatusBarMode();
}

void MainFrame::OnCaseInsensitiveChanged(wxCommandEvent&)
{
    UpdateValidationHint();
}

wxPanel* MainFrame::BuildRightResultsPanel(wxWindow* parent)
{
    wxPanel* panel = new wxPanel(parent);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);

    m_rightNotebook = new wxNotebook(panel, wxID_ANY);

    // --- Tab 1: Found Addresses ---
    wxPanel* resTab = new wxPanel(m_rightNotebook);
    wxBoxSizer* rSizer = new wxBoxSizer(wxVERTICAL);

    wxBoxSizer* resToolbar = new wxBoxSizer(wxHORIZONTAL);
    m_maskKeysChk = new wxCheckBox(resTab, ID_MASK_KEYS, "Mask private keys");
    m_maskKeysChk->SetValue(true);
    resToolbar->Add(m_maskKeysChk, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, 12);

    wxButton* copyAddrBtn = new wxButton(resTab, ID_COPY_ADDRESS, "Copy Address");
    wxButton* copyWifBtn = new wxButton(resTab, ID_COPY_WIF, "Copy WIF");
    wxButton* copyHexBtn = new wxButton(resTab, ID_COPY_HEX, "Copy HEX");
    wxButton* clearResBtn = new wxButton(resTab, ID_CLEAR_RESULTS, "Clear");
    resToolbar->Add(copyAddrBtn, 0, wxRIGHT, 4);
    resToolbar->Add(copyWifBtn, 0, wxRIGHT, 4);
    resToolbar->Add(copyHexBtn, 0, wxRIGHT, 12);
    resToolbar->AddStretchSpacer(1);
    resToolbar->Add(clearResBtn, 0);
    rSizer->Add(resToolbar, 0, wxEXPAND | wxALL, 6);

    m_resultsList = new wxListCtrl(resTab, ID_RESULTS_LIST, wxDefaultPosition, wxDefaultSize,
                                   wxLC_REPORT | wxLC_SINGLE_SEL | wxLC_HRULES);
    m_resultsList->AppendColumn("Time", wxLIST_FORMAT_LEFT, 72);
    m_resultsList->AppendColumn("Pattern", wxLIST_FORMAT_LEFT, 120);
    m_resultsList->AppendColumn("Address", wxLIST_FORMAT_LEFT, 260);
    m_resultsList->AppendColumn("Private Key (WIF)", wxLIST_FORMAT_LEFT, 190);
    m_resultsList->AppendColumn("Private Key (HEX)", wxLIST_FORMAT_LEFT, 150);
    rSizer->Add(m_resultsList, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    wxStaticText* hint = new wxStaticText(
        resTab, wxID_ANY, "Double-click any found address row to inspect and copy full keys.");
    hint->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
    rSizer->Add(hint, 0, wxLEFT | wxRIGHT | wxBOTTOM, 6);

    resTab->SetSizer(rSizer);
    m_rightNotebook->AddPage(resTab, "Found Addresses (0)");

    // --- Tab 2: Activity Log ---
    wxPanel* logTab = new wxPanel(m_rightNotebook);
    wxBoxSizer* lSizer = new wxBoxSizer(wxVERTICAL);

    m_logCtrl = new wxTextCtrl(logTab, wxID_ANY, wxEmptyString,
                               wxDefaultPosition, wxDefaultSize,
        wxTE_MULTILINE | wxTE_READONLY | wxHSCROLL);
    wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
    m_logCtrl->SetFont(mono);
    lSizer->Add(m_logCtrl, 1, wxEXPAND | wxALL, 6);

    wxBoxSizer* logBtns = new wxBoxSizer(wxHORIZONTAL);
    logBtns->AddStretchSpacer(1);
    wxButton* clearLogBtn = new wxButton(logTab, ID_CLEAR_LOG, "Clear Log");
    logBtns->Add(clearLogBtn, 0);
    lSizer->Add(logBtns, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 6);

    logTab->SetSizer(lSizer);
    m_rightNotebook->AddPage(logTab, "Activity Log");

    sizer->Add(m_rightNotebook, 1, wxEXPAND);
    panel->SetSizer(sizer);

    // These controls are connected in the MainFrame event table.

    return panel;
}

std::string MainFrame::MaskSecret(const std::string& secret)
{
    if (secret.size() <= 14)
    {
        return std::string(secret.size(), '*');
    }

    return secret.substr(0, 10) + "........" + secret.substr(secret.size() - 4);
}

bool MainFrame::ParseIntList(const wxString& text, std::vector<int>& out)
{
    out.clear();
    wxString trimmed(text);
    std::string s = trimmed.Trim(true).Trim(false).ToStdString();
    if (s.empty())
    {
        return true;
    }

    std::stringstream ss(s);
    std::string tok;
    while (std::getline(ss, tok, ','))
    {
        try
        {
            out.push_back(std::stoi(tok));
        }
        catch (...)
        {
            return false;
        }
    }

    return true;
}

void MainFrame::AddPatternString(const std::string& raw, bool refresh)
{
    std::string pat = SanitizePattern(raw);
    if (pat.empty())
    {
        return;
    }

    // Avoid duplicate entries
    for (const auto& existing : m_patterns)
    {
        if (existing.pattern == pat)
        {
            return;
        }
    }

    PatternEntry entry;
    entry.pattern = pat;
    entry.fixedChars = CountFixedChars(pat);
    entry.difficulty = VanitySearch::CalcPatternDifficulty(pat);
    entry.target = m_targetSpin->GetValue();

    std::string err;
    int type = -1;
    bool caseSens = !m_caseInsensitiveChk->GetValue();
    entry.valid = VanitySearch::ValidatePattern(pat, caseSens, err, type);
    entry.statusText = entry.valid ? "Ready" : "Invalid";

    m_patterns.push_back(entry);
    if (!entry.valid)
    {
        AppendLog("Warning: invalid pattern \"" + pat + "\" - " + err);
    }

    if (refresh)
    {
        RefreshPatternList();
    }
}

void MainFrame::LoadPatternsFromFile(const wxString& path, bool applyMultiDefault)
{
    std::ifstream in(path.ToStdString());
    if (!in.is_open())
    {
        wxMessageBox("Cannot open file:\n" + path, "Import Error", wxOK | wxICON_ERROR, this);
        return;
    }

    int loaded = 0;
    std::string line;
    while (std::getline(in, line))
    {
        while (!line.empty() && std::isspace((unsigned char) line.back()))
        {
            line.pop_back();
        }

        while (!line.empty() && std::isspace((unsigned char) line.front()))
        {
            line.erase(line.begin());
        }

        if (!line.empty())
        {
            AddPatternString(line, false);
            loaded++;
        }
    }

    if (applyMultiDefault && m_patterns.size() > 1)
    {
        m_targetSpin->SetValue(4);
        for (auto& p : m_patterns)
        {
            p.target = 4;
        }
    }

    RefreshPatternList();
    AppendLog(wxString::Format("Imported %d pattern(s) from %s", loaded, path));
}

void MainFrame::RefreshPatternList()
{
    m_patternList->Freeze();
    m_patternList->DeleteAllItems();
    for (size_t i = 0; i < m_patterns.size(); i++)
    {
        const auto& p = m_patterns[i];
        long idx = m_patternList->InsertItem((long) i, p.pattern);
        m_patternList->SetItem(idx, 1, wxString::Format("%d", p.fixedChars));
        m_patternList->SetItem(idx, 2, wxString::Format("%d/%d", p.found, p.target));
        m_patternList->SetItem(idx, 3, FormatBig(p.difficulty));
        m_patternList->SetItem(idx, 4, p.statusText);
        if (!p.valid)
        {
            m_patternList->SetItemTextColour(idx, wxColour(190, 40, 40));
        }
        else if (p.retired)
        {
            m_patternList->SetItemTextColour(idx, wxColour(30, 130, 60));
        }
    }

    m_patternList->Thaw();
}

void MainFrame::RefreshResultsList()
{
    bool mask = m_maskKeysChk->GetValue();
    m_resultsList->Freeze();
    m_resultsList->DeleteAllItems();
    for (size_t i = 0; i < m_results.size(); i++)
    {
        const auto& r = m_results[i];
        long idx = m_resultsList->InsertItem((long) i, r.timestamp);
        m_resultsList->SetItem(idx, 1, r.pattern);
        m_resultsList->SetItem(idx, 2, r.address);
        m_resultsList->SetItem(idx, 3, mask ? MaskSecret(r.wif) : r.wif);
        m_resultsList->SetItem(idx, 4, mask ? MaskSecret(r.hexKey) : r.hexKey);
    }

    m_resultsList->Thaw();
    m_rightNotebook->SetPageText(0, wxString::Format("Found Addresses (%zu)", m_results.size()));
}

void MainFrame::UpdateValidationHint()
{
    std::string raw = m_patternInput->GetValue().Trim(true).Trim(false).ToStdString();
    if (raw.empty())
    {
        m_validationHint->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
        m_validationHint->SetLabel("Bech32 valid chars: 023456789acdefghjklmnpqrstuvwxyz  (wildcards * ?)");
        return;
    }

    std::string err;
    int type = -1;
    bool caseSens = !m_caseInsensitiveChk->GetValue();
    if (!VanitySearch::ValidatePattern(raw, caseSens, err, type))
    {
        m_validationHint->SetForegroundColour(wxColour(190, 40, 40));
        m_validationHint->SetLabel("Invalid: " + err);
        return;
    }

    double d = VanitySearch::CalcPatternDifficulty(raw);
    double speed = m_lastSpeedMkeys > 0.0 ? m_lastSpeedMkeys * 1e6 : 50e6;
    wxString eta = (d > 0.0) ? VanitySearch::FormatDuration(d / speed) : "-";
    m_validationHint->SetForegroundColour(wxColour(30, 130, 60));
    m_validationHint->SetLabel(wxString::Format("Valid (%s) - Diff: %s | Est. @ %.0f Mkey/s: %s",
                                                type == BECH32 ? "Bech32" : "Base58",
        FormatBig(d), speed / 1e6, eta));
}

void MainFrame::SetControlEnabledRecursive(bool enabled)
{
    m_patternInput->Enable(enabled);
    m_addPatBtn->Enable(enabled);
    m_removePatBtn->Enable(enabled);
    m_clearPatBtn->Enable(enabled);
    m_importPatBtn->Enable(enabled);
    m_addrModeChoice->Enable(enabled);
    m_targetSpin->Enable(enabled);
    m_stopWhenFoundChk->Enable(enabled);
    m_caseInsensitiveChk->Enable(enabled);
    m_saveOutputChk->Enable(enabled);
    m_outputFileCtrl->Enable(enabled && m_saveOutputChk->GetValue());
    m_browseOutBtn->Enable(enabled && m_saveOutputChk->GetValue());

#ifdef WITHGPU
    m_useGpuChk->Enable(enabled);
#endif
    bool gpuOn = enabled && m_useGpuChk->GetValue();
    m_gpuIdCtrl->Enable(gpuOn);
    m_gridSizeCtrl->Enable(gpuOn);
    m_maxFoundSpin->Enable(gpuOn);
    m_cpuThreadSpin->Enable(enabled);
    m_useSseChk->Enable(enabled);
    m_rekeySpin->Enable(enabled);
    m_seedCtrl->Enable(enabled);
    m_paranoiacChk->Enable(enabled);
    m_startPubKeyCtrl->Enable(enabled);
}

void MainFrame::UpdateUiRunningState(bool running)
{
    m_isRunning = running;
    m_startBtn->Enable(!running);
    m_stopBtn->Enable(running);
    SetControlEnabledRecursive(!running);
}

void MainFrame::UpdateStatusBarMode()
{
    bool gpu = m_useGpuChk->GetValue();
    int threads = m_cpuThreadSpin->GetValue();
    wxString mode;
    if (gpu && threads == 0)
    {
        mode = "Compute: Pure GPU";
    }
    else if (gpu && threads > 0)
    {
        mode = wxString::Format("Compute: GPU + %d CPU", threads);
    }
    else
    {
        mode = wxString::Format("Compute: %d CPU thread(s)", threads);
    }

    SetStatusText(mode, 1);
}

void MainFrame::AppendLog(const wxString& msg)
{
    wxString ts = wxDateTime::Now().FormatISOTime();
    m_logCtrl->AppendText(wxString::Format("[%s] %s\n", ts, msg));
}

void MainFrame::OnPatternInputChanged(wxCommandEvent&)
{
    UpdateValidationHint();
}

void MainFrame::OnAddPattern(wxCommandEvent&)
{
    std::string raw = m_patternInput->GetValue().Trim(true).Trim(false).ToStdString();
    if (raw.empty())
    {
        return;
    }

    AddPatternString(raw, true);
    m_patternInput->Clear();
    UpdateValidationHint();
}

void MainFrame::OnRemovePattern(wxCommandEvent&)
{
    std::vector<long> toRemove;
    long item = -1;
    while ((item = m_patternList->GetNextItem(item, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED)) != -1)
    {
        toRemove.push_back(item);
    }

    for (auto it = toRemove.rbegin(); it != toRemove.rend(); ++it)
    {
        if (*it >= 0 && (size_t) * it < m_patterns.size())
        {
            m_patterns.erase(m_patterns.begin() + *it);
        }
    }

    RefreshPatternList();
}

void MainFrame::OnClearPatterns(wxCommandEvent&)
{
    m_patterns.clear();
    RefreshPatternList();
}

void MainFrame::OnImportPatterns(wxCommandEvent&)
{
    wxFileDialog dlg(
        this,
        "Import Pattern File",
        wxEmptyString,
        wxEmptyString,
        "Text files (*.txt)|*.txt|All files (*.*)|*.*",
        wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dlg.ShowModal() == wxID_OK)
    {
        LoadPatternsFromFile(dlg.GetPath(), true);
    }
}

void MainFrame::OnExportPatterns(wxCommandEvent&)
{
    wxFileDialog dlg(
        this,
        "Export Patterns",
        wxEmptyString,
        "patterns.txt",
        "Text files (*.txt)|*.txt|All files (*.*)|*.*",
        wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
    if (dlg.ShowModal() != wxID_OK)
    {
        return;
    }

    std::ofstream out(dlg.GetPath().ToStdString());
    if (!out.is_open())
    {
        wxMessageBox("Could not write file.", "Export Error", wxOK | wxICON_ERROR, this);
        return;
    }

    for (const auto& p : m_patterns)
    {
        out << p.pattern << "\n";
    }

    AppendLog("Exported " + wxString::Format("%zu",
        m_patterns.size()) + " pattern(s) to " + dlg.GetPath());
}

void MainFrame::OnBrowseOutput(wxCommandEvent&)
{
    wxFileDialog dlg(
        this,
        "Select Output File",
        wxEmptyString,
        m_outputFileCtrl->GetValue(),
        "Text files (*.txt)|*.txt|All files (*.*)|*.*",
        wxFD_SAVE);
    if (dlg.ShowModal() == wxID_OK)
    {
        m_outputFileCtrl->SetValue(dlg.GetPath());
        SetStatusText("Output: " + dlg.GetPath(), 2);
    }
}

void MainFrame::OnOpenOutputFile(wxCommandEvent&)
{
    wxString path = m_outputFileCtrl->GetValue().Trim(true).Trim(false);
    if (path.IsEmpty() ||!wxFileExists(path))
    {
        wxMessageBox("Output file does not exist yet:\n" + path,
                     "File Not Found", wxOK | wxICON_INFORMATION, this);
        return;
    }

    wxLaunchDefaultApplication(path);
}

void MainFrame::OnToggleSaveOutput(wxCommandEvent&)
{
    bool en = m_saveOutputChk->GetValue();
    m_outputFileCtrl->Enable(en && !m_isRunning);
    m_browseOutBtn->Enable(en && !m_isRunning);
    SetStatusText(en ? ("Output: " + m_outputFileCtrl->GetValue()) : "Output: Memory only", 2);
}

void MainFrame::OnToggleGpu(wxCommandEvent&)
{
    bool gpuOn = m_useGpuChk->GetValue() && !m_isRunning;
    m_gpuIdCtrl->Enable(gpuOn);
    m_gridSizeCtrl->Enable(gpuOn);
    m_maxFoundSpin->Enable(gpuOn);
    UpdateStatusBarMode();
}

void MainFrame::OnTargetChanged(wxSpinEvent&)
{
    int t = m_targetSpin->GetValue();
    for (auto& p : m_patterns)
    {
        p.target = t;
    }

    RefreshPatternList();
}

void MainFrame::OnToggleMaskKeys(wxCommandEvent&)
{
    RefreshResultsList();
}

void MainFrame::CopySelectedColumn(int field)
{
    long idx = m_resultsList->GetNextItem(-1, wxLIST_NEXT_ALL, wxLIST_STATE_SELECTED);
    if (idx < 0 ||(size_t) idx >= m_results.size())
    {
        return;
    }

    const auto& r = m_results[idx];
    if (field == 0)
    {
        CopyString(this, r.address, "Address");
    }
    else if (field == 1)
    {
        CopyString(this, r.wif, "WIF Private Key");
    }
    else if (field == 2)
    {
        CopyString(this, r.hexKey, "HEX Private Key");
    }
}

void MainFrame::OnCopySelectedAddress(wxCommandEvent&)
{
    CopySelectedColumn(0);
}

void MainFrame::OnCopySelectedWif(wxCommandEvent&)
{
    CopySelectedColumn(1);
}

void MainFrame::OnCopySelectedHex(wxCommandEvent&)
{
    CopySelectedColumn(2);
}

void MainFrame::OnClearResults(wxCommandEvent&)
{
    m_results.clear();
    RefreshResultsList();
}

void MainFrame::OnResultActivated(wxListEvent& evt)
{
    long idx = evt.GetIndex();
    if (idx < 0 ||(size_t) idx >= m_results.size())
    {
        return;
    }

    const auto& r = m_results[idx];
    KeyDetailDialog(this, r.pattern, r.address, r.wif, r.hexKey, r.timestamp).ShowModal();
}

void MainFrame::OnClearLog(wxCommandEvent&)
{
    m_logCtrl->Clear();
}

void MainFrame::OnOpenDifficultyGuide(wxCommandEvent&)
{
    DifficultyDialog(this, m_lastSpeedMkeys > 0.0 ? m_lastSpeedMkeys : 50.0).ShowModal();
}

void MainFrame::OnAbout(wxCommandEvent&)
{
    wxMessageBox(
        "VanitySearch GUI (wxWidgets 3.2)\n"
        "Custom Bech32 Wildcard & Multi-Pattern Edition\n\n"
        "Supports prefix, suffix, floating wildcard (bc1q*word),\n"
        "prefix+suffix wildcard (bc1qpre*suf), multi-pattern retirement,\n"
        "and live ETA telemetry.",
        "About VanitySearch GUI", wxOK | wxICON_INFORMATION, this);
}

void MainFrame::OnStartSearch(wxCommandEvent&)
{
    if (m_isRunning)
    {
        return;
    }

    // Validate options
    bool caseSensitive = !m_caseInsensitiveChk->GetValue();
    std::vector<std::string> validPatterns;
    int detectedType = -1;

    for (auto& p : m_patterns)
    {
        p.found = 0;
        p.retired = false;
        p.target = m_targetSpin->GetValue();
        std::string err;
        int t = -1;
        if (!VanitySearch::ValidatePattern(p.pattern, caseSensitive, err, t))
        {
            p.valid = false;
            p.statusText = "Invalid";
            continue;
        }

        if (detectedType == -1)
        {
            detectedType = t;
        }

        if (t != detectedType)
        {
            p.valid = true;
            p.statusText = "Skipped";
            AppendLog("Skipping \"" + p.pattern + "\" (cannot mix P2PKH, P2SH, and BECH32 in one search)");
            continue;
        }

        p.valid = true;
        p.statusText = "Searching";
        validPatterns.push_back(p.pattern);
    }

    RefreshPatternList();

    if (validPatterns.empty())
    {
        wxMessageBox("Please add at least one valid search pattern first.",
                     "No Valid Patterns", wxOK | wxICON_WARNING, this);
        return;
    }

    bool useGpu = m_useGpuChk->GetValue();
    int cpuThreads = m_cpuThreadSpin->GetValue();
    if (!useGpu && cpuThreads < 1)
    {
        wxMessageBox("Please enable GPU or set CPU Threads to at least 1.",
                     "No Compute Device", wxOK | wxICON_WARNING, this);
        return;
    }

    std::vector<int> gpuIds = {0};
    if (useGpu)
    {
        if (!ParseIntList(m_gpuIdCtrl->GetValue(), gpuIds) || gpuIds.empty())
        {
            wxMessageBox("Invalid GPU ID list (expected e.g. 0 or 0,1).",
                         "Invalid GPU Config", wxOK | wxICON_ERROR, this);
            return;
        }
    }

    std::vector<int> gridSize;
    if (useGpu)
    {
        wxString gText = m_gridSizeCtrl->GetValue().Trim(true).Trim(false);
        if (gText.IsEmpty())
        {
            for (size_t i = 0; i < gpuIds.size(); i++)
            {
                gridSize.push_back(-1);
                gridSize.push_back(128);
            }
        }
        else
        {
            if (!ParseIntList(gText, gridSize) || gridSize.size() != gpuIds.size() * 2)
            {
                wxMessageBox("Grid size must have 2 integers per GPU ID (e.g. 40,128).",
                             "Invalid Grid Size", wxOK | wxICON_ERROR, this);
                return;
            }
        }
    }

    int searchMode = m_addrModeChoice->GetSelection(); // 0=comp, 1=uncomp, 2=both
    Point startPubKey;
    startPubKey.Clear();
    wxString spHex = m_startPubKeyCtrl->GetValue().Trim(true).Trim(false);
    if (!spHex.IsEmpty())
    {
        bool isComp = true;
        startPubKey = m_secp->ParsePublicKeyHex(spHex.ToStdString(), isComp);
        if (startPubKey.isZero())
        {
            wxMessageBox("Invalid Start Public Key hex.",
                         "Invalid Split Key", wxOK | wxICON_ERROR, this);
            return;
        }

        searchMode = isComp ? SEARCH_COMPRESSED : SEARCH_UNCOMPRESSED;
    }

    std::string outputFile = m_saveOutputChk->GetValue()
    ? m_outputFileCtrl->GetValue().Trim(true).Trim(false).ToStdString()
    : "";
    bool stopWhenFound = m_stopWhenFoundChk->GetValue();
    bool useSse = m_useSseChk->GetValue();
    uint32_t maxFound = (uint32_t) m_maxFoundSpin->GetValue();
    uint64_t rekey = (uint64_t) m_rekeySpin->GetValue();
    std::string seed = m_seedCtrl->GetValue().ToStdString();
    bool paranoiac = m_paranoiacChk->GetValue();

    VanitySearch::SetTargetPerPattern(m_targetSpin->GetValue());

    // Reset KPIs
    int totalTarget = (int) validPatterns.size() * ((detectedType == BECH32) ? m_targetSpin->GetValue() : 1);
    m_kpiSpeed->SetLabel("Starting...");
    m_kpiSpeedSub->SetLabel(useGpu ? "Initializing GPU" : wxString::Format("%d CPU thread(s)",
        cpuThreads));
    m_kpiTotal->SetLabel("2^0.00");
    m_kpiTotalSub->SetLabel("0 keys");
    m_kpiTime->SetLabel("0.0s");
    m_kpiTimeSub->SetLabel("ETA: calculating...");
    m_kpiFound->SetLabel(wxString::Format("0 / %d", totalTarget));
    m_kpiFoundSub->SetLabel(wxString::Format("%zu active pattern(s)", validPatterns.size()));
    m_progressGauge->SetValue(0);
    SetStatusText("Searching...", 0);
    SetStatusText(outputFile.empty() ? "Output: Memory only" : ("Output: " + outputFile), 2);
    UpdateStatusBarMode();
    UpdateUiRunningState(true);

    AppendLog(wxString::Format("Starting search for %zu pattern(s) (target %d each)...",
                               validPatterns.size(), m_targetSpin->GetValue()));

    StartWorker(std::move(validPatterns), searchMode, useGpu, stopWhenFound,
                outputFile, useSse, maxFound, rekey, caseSensitive,
        seed, paranoiac, startPubKey, cpuThreads,
        std::move(gpuIds), std::move(gridSize));
}

void MainFrame::OnStopSearch(wxCommandEvent&)
{
    if (!m_isRunning)
    {
        return;
    }

    m_stopRequested = true;
    m_stopBtn->Enable(false);
    SetStatusText("Stopping...", 0);
    AppendLog("Stop requested by user...");
    std::lock_guard<std::mutex> lock(m_engineMutex);
    if (m_engine)
    {
        m_engine->RequestStop();
    }
}

void MainFrame::StartWorker(
    std::vector<std::string> patterns,
    int searchMode,
    bool useGpu,
    bool stopWhenFound,
    std::string outputFile,
    bool useSse,
    uint32_t maxFound,
    uint64_t rekey,
    bool caseSensitive,
    std::string seed,
    bool paranoiacSeed,
    Point startPubKey,
    int cpuThreads,
    std::vector<int> gpuIds,
    std::vector<int> gridSize)
{
    JoinWorker();
    m_stopRequested = false;

    m_workerThread = std::thread([this, patterns, searchMode, useGpu, stopWhenFound,
                                 outputFile, useSse, maxFound, rekey, caseSensitive,
        seed, paranoiacSeed, startPubKey, cpuThreads,
        gpuIds, gridSize]() mutable
        {
            auto engine = std::make_unique<VanitySearch>(
            m_secp, patterns, seed, searchMode, useGpu, stopWhenFound,
            outputFile, useSse, maxFound, rekey, caseSensitive,
            startPubKey, paranoiacSeed);

            VanitySearch* enginePtr = engine.get();
            {
                std::lock_guard<std::mutex> lock(m_engineMutex);
                m_engine = std::move(engine);
                if (m_stopRequested.load() || m_closing.load())
                {
                    m_engine->RequestStop();
            }
        }

            VanityCallbacks cb;
            cb.onProgress =[this](double totalRate, double gpuRate, uint64_t totalKeys,
                                  double elapsedSec, double etaSec,
            int foundCount, int totalTarget)
            {
                if (m_closing.load())
                {
                    return;
            }

                CallAfter([=]()
                {
                    if (m_closing.load())
                    {
                        return;
                }

                    double mTotal = totalRate / 1e6;
                    double mGpu = gpuRate / 1e6;
                    m_lastSpeedMkeys = mTotal;

                    m_kpiSpeed->SetLabel(wxString::Format("%.2f Mkey/s", mTotal));
                    if (gpuRate > 0.0)
                    {
                        m_kpiSpeedSub->SetLabel(wxString::Format("GPU %.2f | CPU %.2f Mkey/s",
                                                                 mGpu, std::max(0.0, mTotal - mGpu)));
                }
                    else
                    {
                        m_kpiSpeedSub->SetLabel("CPU hashing");
                }

                    double logVal = (totalKeys > 0) ? std::log2((double) totalKeys) : 0.0;
                    m_kpiTotal->SetLabel(wxString::Format("2^%.2f", logVal));
                    m_kpiTotalSub->SetLabel(FormatBig((double) totalKeys) + " keys");

                    m_kpiTime->SetLabel(VanitySearch::FormatDuration(elapsedSec));
                    m_kpiTimeSub->SetLabel(etaSec >= 0.0
                    ? ("ETA: " + VanitySearch::FormatDuration(etaSec))
                    : "ETA: N/A");

                    m_kpiFound->SetLabel(wxString::Format("%d / %d", foundCount, totalTarget));
                    if (totalTarget > 0)
                    {
                        int pct = (int) std::min(100.0, (100.0 * foundCount) / totalTarget);
                        m_progressGauge->SetValue(pct);
                }
            });
        };

            cb.onFound =[this](const std::string& addr, const std::string& privWif,
                               const std::string& privHex, const std::string& pattern,
            int pFound, int pTarget)
            {
                if (m_closing.load())
                {
                    return;
            }

                std::string ts = wxDateTime::Now().FormatISOTime().ToStdString();
                CallAfter([=]()
                {
                    if (m_closing.load())
                    {
                        return;
                }

                    FoundEntry entry {ts, pattern, addr, privWif, privHex};
                    m_results.push_back(entry);
                    RefreshResultsList();
                    m_resultsList->EnsureVisible((long) m_results.size() - 1);
                    AppendLog(wxString::Format("FOUND [%s] (%d/%d): %s", pattern, pFound, pTarget, addr));
            });
        };

            cb.onPatternStatus =[this](const std::string& pattern, int foundCount,
                                       int target, bool retired)
            {
                if (m_closing.load())
                {
                    return;
            }

                CallAfter([=]()
                {
                    if (m_closing.load())
                    {
                        return;
                }

                    int activeCount = 0;
                    for (auto& p : m_patterns)
                    {
                        if (p.pattern == pattern)
                        {
                            p.found = foundCount;
                            p.target = target;
                            p.retired = retired;
                            p.statusText = retired ? "Done" : "Searching";
                    }

                        if (p.valid && !p.retired && p.statusText != "Skipped")
                        {
                            activeCount++;
                    }
                }

                    RefreshPatternList();
                    m_kpiFoundSub->SetLabel(wxString::Format("%d active pattern(s)", activeCount));
            });
        };

            cb.onGpuInfo =[this](const std::string& devName)
            {
                if (m_closing.load())
                {
                    return;
            }

                CallAfter([=]()
                {
                    m_activeGpuName = devName;
                    SetStatusText("GPU: " + devName, 1);
            });
        };

            cb.onLog =[this](const std::string& msg)
            {
                if (m_closing.load())
                {
                    return;
            }

                CallAfter([=]()
                {
                    if (!m_closing.load())
                    {
                        AppendLog(msg);
                }
            });
        };

            cb.onFinished =[this](bool stoppedByUser)
            {
                if (m_closing.load())
                {
                    return;
            }

                CallAfter([=]()
                {
                    if (m_closing.load())
                    {
                        return;
                }

                    UpdateUiRunningState(false);
                    SetStatusText(stoppedByUser ? "Stopped" : "Completed", 0);
                    m_kpiSpeedSub->SetLabel(stoppedByUser ? "Stopped by user" : "Completed");
                    AppendLog(stoppedByUser ? "Search stopped." : "Search completed - all targets reached!");
                    if (!stoppedByUser)
                    {
                        m_progressGauge->SetValue(100);
                }
            });
        };

            enginePtr->SetCallbacks(cb);
            enginePtr->Search(cpuThreads, gpuIds, gridSize);
    });
}

void MainFrame::JoinWorker()
{
    m_stopRequested = true;
    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
        if (m_engine)
        {
            m_engine->RequestStop();
        }
    }
    if (m_workerThread.joinable())
    {
        m_workerThread.join();
    }

    {
        std::lock_guard<std::mutex> lock(m_engineMutex);
        m_engine.reset();
    }
}

void MainFrame::OnClose(wxCloseEvent& evt)
{
    if (m_isRunning)
    {
        int ans = wxMessageBox("A search is currently running. Stop it and exit?",
            "Search In Progress", wxYES_NO | wxICON_QUESTION, this);
        if (ans != wxYES)
        {
            evt.Veto();
            return;
        }
    }

    m_closing = true;
    JoinWorker();
    evt.Skip();
}
