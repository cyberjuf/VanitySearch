#ifndef TOOLS_DIALOG_H
#define TOOLS_DIALOG_H

#include <wx/wx.h>
#include <wx/notebook.h>
#include "../SECP256k1.h"

class ToolsDialog : public wxDialog {
public:
  ToolsDialog(wxWindow *parent, Secp256K1 *secp, int initialTab = 0);

private:
  void BuildKeyPairTab(wxNotebook *nb);
  void BuildInspectTab(wxNotebook *nb);
  void BuildReconstructTab(wxNotebook *nb);

  void OnGenerateKeyPair(wxCommandEvent &evt);
  void OnInspectKey(wxCommandEvent &evt);
  void OnBrowsePartialFile(wxCommandEvent &evt);
  void OnBrowseReconstructOut(wxCommandEvent &evt);
  void OnReconstruct(wxCommandEvent &evt);
  void CopyText(const wxString &text, const wxString &label);

  Secp256K1 *m_secp;

  // Key pair generator controls
  wxTextCtrl *m_kpSeed = nullptr;
  wxCheckBox *m_kpParanoiac = nullptr;
  wxChoice *m_kpMode = nullptr;
  wxTextCtrl *m_kpPrivWif = nullptr;
  wxTextCtrl *m_kpPubHex = nullptr;

  // Inspector controls
  wxRadioBox *m_inspectKind = nullptr;
  wxTextCtrl *m_inspectInput = nullptr;
  wxTextCtrl *m_inspectPrivWif = nullptr;
  wxTextCtrl *m_inspectPubHex = nullptr;
  wxTextCtrl *m_inspectP2pkh = nullptr;
  wxTextCtrl *m_inspectP2sh = nullptr;
  wxTextCtrl *m_inspectBech32 = nullptr;

  // Split-key reconstructor controls
  wxTextCtrl *m_rpPrivKey = nullptr;
  wxTextCtrl *m_rpPartialFile = nullptr;
  wxTextCtrl *m_rpOutputFile = nullptr;
  wxTextCtrl *m_rpLog = nullptr;
};

class DifficultyDialog : public wxDialog {
public:
  DifficultyDialog(wxWindow *parent, double currentSpeedMkeys = 50.0);

private:
  void OnEstimateChanged(wxCommandEvent &evt);
  void UpdateEstimate();

  wxTextCtrl *m_patternCtrl = nullptr;
  wxTextCtrl *m_speedCtrl = nullptr;
  wxStaticText *m_statusLbl = nullptr;
  wxStaticText *m_resultLbl = nullptr;
};

class KeyDetailDialog : public wxDialog {
public:
  KeyDetailDialog(wxWindow *parent, const wxString &pattern,
                  const wxString &address, const wxString &wif,
                  const wxString &hexKey, const wxString &timestamp);
};

#endif // TOOLS_DIALOG_H
