#ifndef MAIN_FRAME_H
#define MAIN_FRAME_H

#include <wx/wx.h>
#include <wx/listctrl.h>
#include <wx/notebook.h>
#include <wx/spinctrl.h>
#include <wx/splitter.h>
#include <wx/gauge.h>
#include <wx/collpane.h>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include <string>
#include <atomic>
#include "../SECP256k1.h"
#include "../Vanity.h"

struct PatternEntry {
  std::string pattern;
  int fixedChars = 0;
  double difficulty = 0.0;
  int found = 0;
  int target = 1;
  bool valid = true;
  bool retired = false;
  std::string statusText;
};

struct FoundEntry {
  std::string timestamp;
  std::string pattern;
  std::string address;
  std::string wif;
  std::string hexKey;
};

class MainFrame : public wxFrame {
public:
  explicit MainFrame(Secp256K1 *secp);
  ~MainFrame() override;

private:
  wxDECLARE_EVENT_TABLE();

  // UI construction
  void BuildMenuBar();
  void BuildLayout();
  wxPanel *BuildTelemetryHeader(wxWindow *parent);
  wxPanel *BuildLeftConfigPanel(wxWindow *parent);
  wxPanel *BuildRightResultsPanel(wxWindow *parent);
  wxPanel *MakeKpiCard(wxWindow *parent, const wxString &title,
                       wxStaticText *&valueOut, wxStaticText *&subOut);

  // Actions
  void OnStartSearch(wxCommandEvent &evt);
  void OnStopSearch(wxCommandEvent &evt);
  void OnAddPattern(wxCommandEvent &evt);
  void OnRemovePattern(wxCommandEvent &evt);
  void OnClearPatterns(wxCommandEvent &evt);
  void OnImportPatterns(wxCommandEvent &evt);
  void OnExportPatterns(wxCommandEvent &evt);
  void OnPatternInputChanged(wxCommandEvent &evt);
  void OnCpuThreadsChanged(wxSpinEvent &evt);
  void OnCaseInsensitiveChanged(wxCommandEvent &evt);
  void OnBrowseOutput(wxCommandEvent &evt);
  void OnOpenOutputFile(wxCommandEvent &evt);
  void OnToggleSaveOutput(wxCommandEvent &evt);
  void OnToggleGpu(wxCommandEvent &evt);
  void OnTargetChanged(wxSpinEvent &evt);
  void OnToggleMaskKeys(wxCommandEvent &evt);
  void OnCopySelectedAddress(wxCommandEvent &evt);
  void OnCopySelectedWif(wxCommandEvent &evt);
  void OnCopySelectedHex(wxCommandEvent &evt);
  void OnClearResults(wxCommandEvent &evt);
  void OnResultActivated(wxListEvent &evt);
  void OnClearLog(wxCommandEvent &evt);
  void OnOpenDifficultyGuide(wxCommandEvent &evt);
  void OnAbout(wxCommandEvent &evt);
  void OnExit(wxCommandEvent &evt);
  void OnOpenKeyPairTool(wxCommandEvent &evt);
  void OnOpenInspectorTool(wxCommandEvent &evt);
  void OnOpenReconstructTool(wxCommandEvent &evt);
  void OnClose(wxCloseEvent &evt);

  // Helpers
  void AddPatternString(const std::string &raw, bool refresh = true);
  void LoadPatternsFromFile(const wxString &path, bool applyMultiDefault);
  void RefreshPatternList();
  void RefreshResultsList();
  void UpdateValidationHint();
  void UpdateUiRunningState(bool running);
  void UpdateStatusBarMode();
  void AppendLog(const wxString &msg);
  void CopySelectedColumn(int field);
  void SetControlEnabledRecursive(bool enabled);
  static std::string MaskSecret(const std::string &secret);
  static bool ParseIntList(const wxString &text, std::vector<int> &out);

  // Search worker
  void StartWorker(std::vector<std::string> patterns, int searchMode,
                   bool useGpu, bool stopWhenFound, std::string outputFile,
                   bool useSse, uint32_t maxFound, uint64_t rekey,
                   bool caseSensitive, std::string seed, bool paranoiacSeed,
                   Point startPubKey, int cpuThreads,
                   std::vector<int> gpuIds, std::vector<int> gridSize);
  void JoinWorker();

  Secp256K1 *m_secp;
  std::mutex m_engineMutex;
  std::unique_ptr<VanitySearch> m_engine;
  std::thread m_workerThread;
  std::atomic<bool> m_isRunning{false};
  std::atomic<bool> m_stopRequested{false};
  std::atomic<bool> m_closing{false};
  double m_lastSpeedMkeys = 0.0;
  std::string m_activeGpuName;

  // Data models
  std::vector<PatternEntry> m_patterns;
  std::vector<FoundEntry> m_results;

  // Header telemetry widgets
  wxStaticText *m_kpiSpeed = nullptr;
  wxStaticText *m_kpiSpeedSub = nullptr;
  wxStaticText *m_kpiTotal = nullptr;
  wxStaticText *m_kpiTotalSub = nullptr;
  wxStaticText *m_kpiTime = nullptr;
  wxStaticText *m_kpiTimeSub = nullptr;
  wxStaticText *m_kpiFound = nullptr;
  wxStaticText *m_kpiFoundSub = nullptr;
  wxGauge *m_progressGauge = nullptr;
  wxButton *m_startBtn = nullptr;
  wxButton *m_stopBtn = nullptr;
  wxButton *m_openOutBtn = nullptr;

  // Left panel widgets
  wxTextCtrl *m_patternInput = nullptr;
  wxStaticText *m_validationHint = nullptr;
  wxListCtrl *m_patternList = nullptr;
  wxButton *m_addPatBtn = nullptr;
  wxButton *m_removePatBtn = nullptr;
  wxButton *m_clearPatBtn = nullptr;
  wxButton *m_importPatBtn = nullptr;
  wxButton *m_exportPatBtn = nullptr;

  wxChoice *m_addrModeChoice = nullptr;
  wxSpinCtrl *m_targetSpin = nullptr;
  wxCheckBox *m_stopWhenFoundChk = nullptr;
  wxCheckBox *m_caseInsensitiveChk = nullptr;
  wxCheckBox *m_saveOutputChk = nullptr;
  wxTextCtrl *m_outputFileCtrl = nullptr;
  wxButton *m_browseOutBtn = nullptr;

  // Compute & advanced widgets
  wxCheckBox *m_useGpuChk = nullptr;
  wxTextCtrl *m_gpuIdCtrl = nullptr;
  wxTextCtrl *m_gridSizeCtrl = nullptr;
  wxSpinCtrl *m_cpuThreadSpin = nullptr;
  wxSpinCtrl *m_maxFoundSpin = nullptr;
  wxCheckBox *m_useSseChk = nullptr;
  wxSpinCtrl *m_rekeySpin = nullptr;
  wxTextCtrl *m_seedCtrl = nullptr;
  wxCheckBox *m_paranoiacChk = nullptr;
  wxTextCtrl *m_startPubKeyCtrl = nullptr;

  // Right panel widgets
  wxNotebook *m_rightNotebook = nullptr;
  wxListCtrl *m_resultsList = nullptr;
  wxCheckBox *m_maskKeysChk = nullptr;
  wxTextCtrl *m_logCtrl = nullptr;
};

#endif // MAIN_FRAME_H
