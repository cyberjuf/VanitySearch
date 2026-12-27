#include "ToolsDialog.h"
#include "../Vanity.h"
#include "../Timer.h"
#include "../hash/sha256.h"
#include "../hash/sha512.h"
#include <wx/clipbrd.h>
#include <wx/filedlg.h>
#include <wx/listctrl.h>
#include <wx/statline.h>
#include <fstream>
#include <vector>
#include <string>
#include <cmath>

namespace {

wxTextCtrl *MakeReadOnlyMono(wxWindow *parent, long extraStyle = 0) {
  wxTextCtrl *ctrl = new wxTextCtrl(parent, wxID_ANY, wxEmptyString,
                                    wxDefaultPosition, wxDefaultSize,
                                    wxTE_READONLY | extraStyle);
  wxFont f(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
  ctrl->SetFont(f);
  return ctrl;
}

void CopyToClipboard(wxWindow *parent, const wxString &text, const wxString &label) {
  if (text.IsEmpty()) return;
  if (wxTheClipboard->Open()) {
    wxTheClipboard->SetData(new wxTextDataObject(text));
    wxTheClipboard->Close();
  } else {
    wxMessageBox("Could not open clipboard to copy " + label + ".",
                 "Clipboard Error", wxOK | wxICON_ERROR, parent);
  }
}

wxString FormatBigNumber(double val) {
  if (val <= 0.0 || !std::isfinite(val)) return "N/A";
  if (val >= 1e12) return wxString::Format("%.2f T", val / 1e12);
  if (val >= 1e9) return wxString::Format("%.2f B", val / 1e9);
  if (val >= 1e6) return wxString::Format("%.2f M", val / 1e6);
  if (val >= 1e3) return wxString::Format("%.2f K", val / 1e3);
  return wxString::Format("%.0f", val);
}

} // namespace

// ----------------------------------------------------------------------------
// ToolsDialog
// ----------------------------------------------------------------------------

ToolsDialog::ToolsDialog(wxWindow *parent, Secp256K1 *secp, int initialTab)
    : wxDialog(parent, wxID_ANY, "VanitySearch Key & Address Tools",
               wxDefaultPosition, wxSize(680, 480),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER),
      m_secp(secp) {

  wxBoxSizer *root = new wxBoxSizer(wxVERTICAL);
  wxNotebook *nb = new wxNotebook(this, wxID_ANY);

  BuildKeyPairTab(nb);
  BuildInspectTab(nb);
  BuildReconstructTab(nb);

  if (initialTab >= 0 && initialTab < (int)nb->GetPageCount()) {
    nb->SetSelection(initialTab);
  }

  root->Add(nb, 1, wxEXPAND | wxALL, 10);

  wxStdDialogButtonSizer *btnSizer = new wxStdDialogButtonSizer();
  btnSizer->AddButton(new wxButton(this, wxID_CLOSE, "Close"));
  btnSizer->Realize();
  Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CLOSE); }, wxID_CLOSE);
  root->Add(btnSizer, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  SetSizer(root);
  SetMinSize(wxSize(580, 420));
  CentreOnParent();
}

void ToolsDialog::CopyText(const wxString &text, const wxString &label) {
  CopyToClipboard(this, text, label);
}

void ToolsDialog::BuildKeyPairTab(wxNotebook *nb) {
  wxPanel *panel = new wxPanel(nb);
  wxBoxSizer *sizer = new wxBoxSizer(wxVERTICAL);

  wxStaticText *desc = new wxStaticText(
      panel, wxID_ANY,
      "Generate a deterministic secp256k1 key pair from a seed passphrase (same algorithm as -kp).");
  desc->Wrap(600);
  sizer->Add(desc, 0, wxALL, 10);

  wxFlexGridSizer *grid = new wxFlexGridSizer(2, 8, 10);
  grid->AddGrowableCol(1, 1);

  grid->Add(new wxStaticText(panel, wxID_ANY, "Seed (min 8 chars):"), 0, wxALIGN_CENTER_VERTICAL);
  m_kpSeed = new wxTextCtrl(panel, wxID_ANY, wxEmptyString);
  grid->Add(m_kpSeed, 1, wxEXPAND);

  grid->Add(new wxStaticText(panel, wxID_ANY, "Compression:"), 0, wxALIGN_CENTER_VERTICAL);
  wxArrayString modes;
  modes.Add("Compressed");
  modes.Add("Uncompressed");
  m_kpMode = new wxChoice(panel, wxID_ANY, wxDefaultPosition, wxDefaultSize, modes);
  m_kpMode->SetSelection(0);
  grid->Add(m_kpMode, 0, wxEXPAND);

  grid->AddSpacer(1);
  m_kpParanoiac = new wxCheckBox(panel, wxID_ANY, "Paranoiac seed (-ps: mix with CSPRNG random bytes)");
  m_kpParanoiac->SetValue(true);
  grid->Add(m_kpParanoiac, 0);

  sizer->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  wxButton *genBtn = new wxButton(panel, wxID_ANY, "Generate Key Pair");
  genBtn->Bind(wxEVT_BUTTON, &ToolsDialog::OnGenerateKeyPair, this);
  sizer->Add(genBtn, 0, wxALIGN_LEFT | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  sizer->Add(new wxStaticLine(panel), 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  wxFlexGridSizer *outGrid = new wxFlexGridSizer(3, 8, 8);
  outGrid->AddGrowableCol(1, 1);

  outGrid->Add(new wxStaticText(panel, wxID_ANY, "Private Key (WIF):"), 0, wxALIGN_CENTER_VERTICAL);
  m_kpPrivWif = MakeReadOnlyMono(panel);
  outGrid->Add(m_kpPrivWif, 1, wxEXPAND);
  wxButton *copyPriv = new wxButton(panel, wxID_ANY, "Copy");
  copyPriv->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { CopyText(m_kpPrivWif->GetValue(), "Private Key"); });
  outGrid->Add(copyPriv, 0);

  outGrid->Add(new wxStaticText(panel, wxID_ANY, "Public Key (HEX):"), 0, wxALIGN_CENTER_VERTICAL);
  m_kpPubHex = MakeReadOnlyMono(panel);
  outGrid->Add(m_kpPubHex, 1, wxEXPAND);
  wxButton *copyPub = new wxButton(panel, wxID_ANY, "Copy");
  copyPub->Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { CopyText(m_kpPubHex->GetValue(), "Public Key"); });
  outGrid->Add(copyPub, 0);

  sizer->Add(outGrid, 0, wxEXPAND | wxLEFT | wxRIGHT, 10);

  panel->SetSizer(sizer);
  nb->AddPage(panel, "Key Pair (-kp)");
}

void ToolsDialog::BuildInspectTab(wxNotebook *nb) {
  wxPanel *panel = new wxPanel(nb);
  wxBoxSizer *sizer = new wxBoxSizer(wxVERTICAL);

  wxArrayString choices;
  choices.Add("Private Key - WIF or HEX (-cp)");
  choices.Add("Public Key - HEX (-ca)");
  m_inspectKind = new wxRadioBox(panel, wxID_ANY, "Input Type",
                                 wxDefaultPosition, wxDefaultSize, choices, 1, wxRA_SPECIFY_ROWS);
  sizer->Add(m_inspectKind, 0, wxEXPAND | wxALL, 10);

  wxBoxSizer *inRow = new wxBoxSizer(wxHORIZONTAL);
  m_inspectInput = new wxTextCtrl(panel, wxID_ANY, wxEmptyString);
  wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
  m_inspectInput->SetFont(mono);
  inRow->Add(m_inspectInput, 1, wxEXPAND | wxRIGHT, 8);
  wxButton *calcBtn = new wxButton(panel, wxID_ANY, "Compute Addresses");
  calcBtn->Bind(wxEVT_BUTTON, &ToolsDialog::OnInspectKey, this);
  inRow->Add(calcBtn, 0);
  sizer->Add(inRow, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  wxFlexGridSizer *outGrid = new wxFlexGridSizer(3, 6, 8);
  outGrid->AddGrowableCol(1, 1);

  auto addRow = [&](const wxString &label, wxTextCtrl *&ctrl) {
    outGrid->Add(new wxStaticText(panel, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    ctrl = MakeReadOnlyMono(panel);
    outGrid->Add(ctrl, 1, wxEXPAND);
    wxButton *btn = new wxButton(panel, wxID_ANY, "Copy");
    btn->Bind(wxEVT_BUTTON, [this, ctrl, label](wxCommandEvent &) {
      CopyText(ctrl->GetValue(), label);
    });
    outGrid->Add(btn, 0);
  };

  addRow("Priv (WIF):", m_inspectPrivWif);
  addRow("PubKey (HEX):", m_inspectPubHex);
  addRow("Addr (P2PKH):", m_inspectP2pkh);
  addRow("Addr (P2SH):", m_inspectP2sh);
  addRow("Addr (BECH32):", m_inspectBech32);

  sizer->Add(outGrid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  panel->SetSizer(sizer);
  nb->AddPage(panel, "Inspector (-cp / -ca)");
}

void ToolsDialog::BuildReconstructTab(wxNotebook *nb) {
  wxPanel *panel = new wxPanel(nb);
  wxBoxSizer *sizer = new wxBoxSizer(wxVERTICAL);

  wxStaticText *desc = new wxStaticText(
      panel, wxID_ANY,
      "Reconstruct final private key(s) from your base private key and a partial-key file (-rp).");
  desc->Wrap(600);
  sizer->Add(desc, 0, wxALL, 10);

  wxFlexGridSizer *grid = new wxFlexGridSizer(3, 8, 8);
  grid->AddGrowableCol(1, 1);

  grid->Add(new wxStaticText(panel, wxID_ANY, "Base PrivKey (WIF):"), 0, wxALIGN_CENTER_VERTICAL);
  m_rpPrivKey = new wxTextCtrl(panel, wxID_ANY);
  wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
  m_rpPrivKey->SetFont(mono);
  grid->Add(m_rpPrivKey, 1, wxEXPAND);
  grid->AddSpacer(1);

  grid->Add(new wxStaticText(panel, wxID_ANY, "Partial Key File:"), 0, wxALIGN_CENTER_VERTICAL);
  m_rpPartialFile = new wxTextCtrl(panel, wxID_ANY);
  grid->Add(m_rpPartialFile, 1, wxEXPAND);
  wxButton *browsePartial = new wxButton(panel, wxID_ANY, "Browse...");
  browsePartial->Bind(wxEVT_BUTTON, &ToolsDialog::OnBrowsePartialFile, this);
  grid->Add(browsePartial, 0);

  grid->Add(new wxStaticText(panel, wxID_ANY, "Save Output (optional):"), 0, wxALIGN_CENTER_VERTICAL);
  m_rpOutputFile = new wxTextCtrl(panel, wxID_ANY);
  grid->Add(m_rpOutputFile, 1, wxEXPAND);
  wxButton *browseOut = new wxButton(panel, wxID_ANY, "Browse...");
  browseOut->Bind(wxEVT_BUTTON, &ToolsDialog::OnBrowseReconstructOut, this);
  grid->Add(browseOut, 0);

  sizer->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  wxButton *runBtn = new wxButton(panel, wxID_ANY, "Reconstruct Keys");
  runBtn->Bind(wxEVT_BUTTON, &ToolsDialog::OnReconstruct, this);
  sizer->Add(runBtn, 0, wxLEFT | wxRIGHT | wxBOTTOM, 10);

  m_rpLog = MakeReadOnlyMono(panel, wxTE_MULTILINE);
  sizer->Add(m_rpLog, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  panel->SetSizer(sizer);
  nb->AddPage(panel, "Split-Key (-rp)");
}

void ToolsDialog::OnGenerateKeyPair(wxCommandEvent &) {
  std::string seed = m_kpSeed->GetValue().ToStdString();
  if (seed.length() < 8) {
    wxMessageBox("Please enter a seed of at least 8 characters.",
                 "Seed Too Short", wxOK | wxICON_WARNING, this);
    return;
  }
  if (m_kpParanoiac->GetValue()) {
    seed += Timer::getSeed(32);
  }
  bool compressed = (m_kpMode->GetSelection() == 0);

  std::string salt = "VanitySearch";
  unsigned char hseed[64];
  pbkdf2_hmac_sha512(hseed, 64, (const uint8_t *)seed.c_str(), seed.length(),
                     (const uint8_t *)salt.c_str(), salt.length(), 2048);

  Int privKey;
  privKey.SetInt32(0);
  sha256(hseed, 64, (unsigned char *)privKey.bits64);
  Point p = m_secp->ComputePublicKey(&privKey);

  m_kpPrivWif->SetValue(m_secp->GetPrivAddress(compressed, privKey));
  m_kpPubHex->SetValue(m_secp->GetPublicKeyHex(compressed, p));
}

void ToolsDialog::OnInspectKey(wxCommandEvent &) {
  wxString input = m_inspectInput->GetValue().Trim(true).Trim(false);
  if (input.IsEmpty()) return;

  std::string s = input.ToStdString();
  m_inspectPrivWif->Clear();
  m_inspectPubHex->Clear();
  m_inspectP2pkh->Clear();
  m_inspectP2sh->Clear();
  m_inspectBech32->Clear();

  if (m_inspectKind->GetSelection() == 0) {
    // Private key (WIF or HEX)
    Int k;
    bool isComp = true;
    if (s[0] == '5' || s[0] == 'K' || s[0] == 'L') {
      k = m_secp->DecodePrivateKey((char *)s.c_str(), &isComp);
      if (k.IsNegative()) {
        wxMessageBox("Invalid WIF private key.", "Invalid Key", wxOK | wxICON_ERROR, this);
        return;
      }
    } else {
      if (s.rfind("0x", 0) == 0 || s.rfind("0X", 0) == 0) s = s.substr(2);
      k.SetBase16((char *)s.c_str());
    }
    Point p = m_secp->ComputePublicKey(&k);
    m_inspectPrivWif->SetValue(m_secp->GetPrivAddress(isComp, k));
    m_inspectPubHex->SetValue(m_secp->GetPublicKeyHex(isComp, p));
    m_inspectP2pkh->SetValue(m_secp->GetAddress(P2PKH, isComp, p));
    m_inspectP2sh->SetValue(m_secp->GetAddress(P2SH, isComp, p));
    m_inspectBech32->SetValue(m_secp->GetAddress(BECH32, isComp, p));
  } else {
    // Public key HEX
    bool isComp = true;
    Point p = m_secp->ParsePublicKeyHex(s, isComp);
    if (p.isZero()) {
      wxMessageBox("Invalid public key hex.", "Invalid Key", wxOK | wxICON_ERROR, this);
      return;
    }
    m_inspectPubHex->SetValue(m_secp->GetPublicKeyHex(isComp, p));
    m_inspectP2pkh->SetValue(m_secp->GetAddress(P2PKH, isComp, p));
    m_inspectP2sh->SetValue(m_secp->GetAddress(P2SH, isComp, p));
    m_inspectBech32->SetValue(m_secp->GetAddress(BECH32, isComp, p));
  }
}

void ToolsDialog::OnBrowsePartialFile(wxCommandEvent &) {
  wxFileDialog dlg(this, "Select Partial Key File", wxEmptyString, wxEmptyString,
                   "Text files (*.txt)|*.txt|All files (*.*)|*.*",
                   wxFD_OPEN | wxFD_FILE_MUST_EXIST);
  if (dlg.ShowModal() == wxID_OK) {
    m_rpPartialFile->SetValue(dlg.GetPath());
  }
}

void ToolsDialog::OnBrowseReconstructOut(wxCommandEvent &) {
  wxFileDialog dlg(this, "Save Reconstructed Keys", wxEmptyString, "reconstructed.txt",
                   "Text files (*.txt)|*.txt|All files (*.*)|*.*",
                   wxFD_SAVE | wxFD_OVERWRITE_PROMPT);
  if (dlg.ShowModal() == wxID_OK) {
    m_rpOutputFile->SetValue(dlg.GetPath());
  }
}

void ToolsDialog::OnReconstruct(wxCommandEvent &) {
  m_rpLog->Clear();
  std::string privAddr = m_rpPrivKey->GetValue().Trim(true).Trim(false).ToStdString();
  std::string fileName = m_rpPartialFile->GetValue().Trim(true).Trim(false).ToStdString();
  std::string outPath = m_rpOutputFile->GetValue().Trim(true).Trim(false).ToStdString();

  if (privAddr.empty() || fileName.empty()) {
    wxMessageBox("Please provide both your base private key and the partial key file.",
                 "Missing Input", wxOK | wxICON_WARNING, this);
    return;
  }

  bool compressed = true;
  Int privKey = m_secp->DecodePrivateKey((char *)privAddr.c_str(), &compressed);
  if (privKey.IsNegative()) {
    m_rpLog->AppendText("Error: Invalid base private key.\n");
    return;
  }

  std::ifstream inFile(fileName);
  if (!inFile.is_open()) {
    m_rpLog->AppendText("Error: Cannot open partial key file.\n");
    return;
  }

  std::vector<std::string> lines;
  std::string line;
  while (std::getline(inFile, line)) {
    while (!line.empty() && std::isspace((unsigned char)line.back())) line.pop_back();
    if (!line.empty()) lines.push_back(line);
  }

  Int lambda;
  Int lambda2;
  lambda.SetBase16("5363ad4cc05c30e0a5261c028812645a122e22ea20816678df02967c1b23bd72");
  lambda2.SetBase16("ac9c52b33fa3cf1f5ad9e3fd77ed9ba4a880b9fc8ec739c2e0cfc810b51283ce");

  std::ofstream outFile;
  if (!outPath.empty()) {
    outFile.open(outPath, std::ios::app);
  }

  int reconstructed = 0;
  for (size_t i = 0; i + 1 < lines.size(); i += 2) {
    if (lines[i].rfind("PubAddress: ", 0) != 0 || lines[i + 1].rfind("PartialPriv: ", 0) != 0) {
      m_rpLog->AppendText(wxString::Format("Skipping invalid entry at line %zu.\n", i + 1));
      continue;
    }

    std::string addr = lines[i].substr(12);
    std::string partialPrivAddr = lines[i + 1].substr(13);
    int addrType = P2PKH;
    if (addr[0] == '1') addrType = P2PKH;
    else if (addr[0] == '3') addrType = P2SH;
    else if (addr[0] == 'b' || addr[0] == 'B') addrType = BECH32;
    else {
      m_rpLog->AppendText("Unsupported address format: " + addr + "\n");
      continue;
    }

    bool partialMode = true;
    Int partialPrivKey = m_secp->DecodePrivateKey((char *)partialPrivAddr.c_str(), &partialMode);
    if (partialPrivKey.IsNegative() || partialMode != compressed) {
      m_rpLog->AppendText("Warning: Invalid or mismatched compression mode for " + addr + "\n");
      continue;
    }

    bool found = false;
    for (int sym = 0; sym < 2 && !found; sym++) {
      for (int endo = 0; endo < 3 && !found; endo++) {
        Int e(&privKey);
        if (endo == 1) e.ModMulK1order(&lambda);
        else if (endo == 2) e.ModMulK1order(&lambda2);
        if (sym == 1) {
          e.Neg();
          e.Add(&m_secp->order);
        }
        Int fullPriv;
        fullPriv.ModAddK1order(&e, &partialPrivKey);
        Point p = m_secp->ComputePublicKey(&fullPriv);
        if (m_secp->GetAddress(addrType, compressed, p) == addr) {
          found = true;
          reconstructed++;
          std::string wif = m_secp->GetPrivAddress(compressed, fullPriv);
          std::string hex = fullPriv.GetBase16();
          const char *prefix = (addrType == P2PKH) ? "p2pkh:" : (addrType == P2SH) ? "p2wpkh-p2sh:" : "p2wpkh:";
          wxString block = wxString::Format("\nPub Addr: %s\nPriv (WIF): %s%s\nPriv (HEX): 0x%s\n",
                                            addr, prefix, wif, hex);
          m_rpLog->AppendText(block);
          if (outFile.is_open()) outFile << block.ToStdString();
        }
      }
    }

    if (!found) {
      m_rpLog->AppendText("Unable to reconstruct key for: " + addr + "\n");
    }
  }

  m_rpLog->AppendText(wxString::Format("\nDone. Reconstructed %d key(s).\n", reconstructed));
}

// ----------------------------------------------------------------------------
// DifficultyDialog
// ----------------------------------------------------------------------------

DifficultyDialog::DifficultyDialog(wxWindow *parent, double currentSpeedMkeys)
    : wxDialog(parent, wxID_ANY, "Bech32 Rules & Difficulty Estimator",
               wxDefaultPosition, wxSize(600, 440),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {

  wxBoxSizer *root = new wxBoxSizer(wxVERTICAL);

  wxStaticBoxSizer *rulesBox = new wxStaticBoxSizer(wxVERTICAL, this, "Bech32 Wildcard Rules");
  wxStaticText *rules = new wxStaticText(
      rulesBox->GetStaticBox(), wxID_ANY,
      "Valid characters after bc1q:  023456789acdefghjklmnpqrstuvwxyz\n"
      "Forbidden characters:         1, b, i, o  (except the leading bc1 prefix)\n"
      "Wildcards:                    * (any chars) and ? (single char)\n"
      "Examples:                     bc1q*puppy   |   bc1qpuppy*pup   |   bc1qhyper*");
  wxFont mono(9, wxFONTFAMILY_TELETYPE, wxFONTSTYLE_NORMAL, wxFONTWEIGHT_NORMAL);
  rules->SetFont(mono);
  rulesBox->Add(rules, 0, wxALL, 8);
  root->Add(rulesBox, 0, wxEXPAND | wxALL, 10);

  wxStaticBoxSizer *calcBox = new wxStaticBoxSizer(wxVERTICAL, this, "Interactive Estimator");
  wxFlexGridSizer *grid = new wxFlexGridSizer(2, 6, 8);
  grid->AddGrowableCol(1, 1);

  grid->Add(new wxStaticText(calcBox->GetStaticBox(), wxID_ANY, "Pattern:"), 0, wxALIGN_CENTER_VERTICAL);
  m_patternCtrl = new wxTextCtrl(calcBox->GetStaticBox(), wxID_ANY, "bc1q*hyperjuf");
  m_patternCtrl->SetFont(mono);
  m_patternCtrl->Bind(wxEVT_TEXT, &DifficultyDialog::OnEstimateChanged, this);
  grid->Add(m_patternCtrl, 1, wxEXPAND);

  grid->Add(new wxStaticText(calcBox->GetStaticBox(), wxID_ANY, "Speed (Mkey/s):"), 0, wxALIGN_CENTER_VERTICAL);
  m_speedCtrl = new wxTextCtrl(calcBox->GetStaticBox(), wxID_ANY,
                               wxString::Format("%.2f", currentSpeedMkeys > 0.0 ? currentSpeedMkeys : 50.0));
  m_speedCtrl->Bind(wxEVT_TEXT, &DifficultyDialog::OnEstimateChanged, this);
  grid->Add(m_speedCtrl, 1, wxEXPAND);

  calcBox->Add(grid, 0, wxEXPAND | wxALL, 8);

  m_statusLbl = new wxStaticText(calcBox->GetStaticBox(), wxID_ANY, wxEmptyString);
  calcBox->Add(m_statusLbl, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);

  m_resultLbl = new wxStaticText(calcBox->GetStaticBox(), wxID_ANY, wxEmptyString);
  wxFont boldFont = m_resultLbl->GetFont().Bold();
  m_resultLbl->SetFont(boldFont);
  calcBox->Add(m_resultLbl, 0, wxLEFT | wxRIGHT | wxBOTTOM, 8);
  root->Add(calcBox, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  wxListCtrl *refTable = new wxListCtrl(this, wxID_ANY, wxDefaultPosition, wxDefaultSize,
                                        wxLC_REPORT | wxLC_SINGLE_SEL);
  refTable->AppendColumn("Example Pattern", wxLIST_FORMAT_LEFT, 160);
  refTable->AppendColumn("Fixed Chars", wxLIST_FORMAT_RIGHT, 90);
  refTable->AppendColumn("Difficulty (D)", wxLIST_FORMAT_RIGHT, 120);
  refTable->AppendColumn("ETA @ 50 Mkey/s", wxLIST_FORMAT_RIGHT, 140);

  const char *examples[] = { "bc1q*cat", "bc1q*luna", "bc1q*puppy", "bc1q*custom", "bc1q*hyperjuf", "bc1qpuppy*pup" };
  for (int i = 0; i < 6; i++) {
    double d = VanitySearch::CalcPatternDifficulty(examples[i]);
    std::string s = examples[i];
    int fixed = 0;
    for (size_t k = 4; k < s.size(); k++) {
      if (s[k] != '*' && s[k] != '?') fixed++;
    }
    long idx = refTable->InsertItem(i, examples[i]);
    refTable->SetItem(idx, 1, wxString::Format("%d", fixed));
    refTable->SetItem(idx, 2, FormatBigNumber(d));
    refTable->SetItem(idx, 3, VanitySearch::FormatDuration(d / 50e6));
  }
  root->Add(refTable, 1, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  wxStdDialogButtonSizer *btns = new wxStdDialogButtonSizer();
  btns->AddButton(new wxButton(this, wxID_CLOSE, "Close"));
  btns->Realize();
  Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CLOSE); }, wxID_CLOSE);
  root->Add(btns, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  SetSizer(root);
  UpdateEstimate();
  CentreOnParent();
}

void DifficultyDialog::OnEstimateChanged(wxCommandEvent &) {
  UpdateEstimate();
}

void DifficultyDialog::UpdateEstimate() {
  std::string pat = m_patternCtrl->GetValue().Trim(true).Trim(false).ToStdString();
  double speedM = 0.0;
  m_speedCtrl->GetValue().ToDouble(&speedM);

  std::string err;
  int type = -1;
  if (!VanitySearch::ValidatePattern(pat, true, err, type)) {
    m_statusLbl->SetForegroundColour(wxColour(190, 40, 40));
    m_statusLbl->SetLabel("Invalid: " + err);
    m_resultLbl->SetLabel("Difficulty: N/A   |   Expected Time: N/A");
    return;
  }

  double d = VanitySearch::CalcPatternDifficulty(pat);
  m_statusLbl->SetForegroundColour(wxColour(30, 130, 60));
  m_statusLbl->SetLabel(type == BECH32 ? "Valid Bech32 pattern" : "Valid Base58 pattern");

  wxString etaStr = "N/A";
  if (d > 0.0 && speedM > 0.0) {
    etaStr = VanitySearch::FormatDuration(d / (speedM * 1e6));
  }
  m_resultLbl->SetLabel(wxString::Format("Difficulty: %s   |   Expected Time: %s",
                                         FormatBigNumber(d), etaStr));
}

// ----------------------------------------------------------------------------
// KeyDetailDialog
// ----------------------------------------------------------------------------

KeyDetailDialog::KeyDetailDialog(wxWindow *parent, const wxString &pattern,
                                 const wxString &address, const wxString &wif,
                                 const wxString &hexKey, const wxString &timestamp)
    : wxDialog(parent, wxID_ANY, "Found Address Details",
               wxDefaultPosition, wxSize(640, 290),
               wxDEFAULT_DIALOG_STYLE | wxRESIZE_BORDER) {

  wxBoxSizer *root = new wxBoxSizer(wxVERTICAL);

  wxStaticText *hdr = new wxStaticText(
      this, wxID_ANY,
      wxString::Format("Pattern: %s   |   Found at: %s", pattern, timestamp));
  hdr->SetFont(hdr->GetFont().Bold());
  root->Add(hdr, 0, wxALL, 12);

  wxFlexGridSizer *grid = new wxFlexGridSizer(3, 8, 8);
  grid->AddGrowableCol(1, 1);

  auto addField = [&](const wxString &label, const wxString &value) {
    grid->Add(new wxStaticText(this, wxID_ANY, label), 0, wxALIGN_CENTER_VERTICAL);
    wxTextCtrl *tc = MakeReadOnlyMono(this);
    tc->SetValue(value);
    grid->Add(tc, 1, wxEXPAND);
    wxButton *btn = new wxButton(this, wxID_ANY, "Copy");
    btn->Bind(wxEVT_BUTTON, [this, value, label](wxCommandEvent &) {
      CopyToClipboard(this, value, label);
    });
    grid->Add(btn, 0);
  };

  addField("Public Address:", address);
  addField("Private Key (WIF):", wif);
  addField("Private Key (HEX):", hexKey);

  root->Add(grid, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 12);

  wxStaticText *tip = new wxStaticText(
      this, wxID_ANY,
      "Electrum Import: File > New/Restore > Import Bitcoin addresses or private keys, then paste the WIF line.");
  tip->Wrap(590);
  tip->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
  root->Add(tip, 0, wxLEFT | wxRIGHT | wxBOTTOM, 12);

  wxStdDialogButtonSizer *btns = new wxStdDialogButtonSizer();
  btns->AddButton(new wxButton(this, wxID_CLOSE, "Close"));
  btns->Realize();
  Bind(wxEVT_BUTTON, [this](wxCommandEvent &) { EndModal(wxID_CLOSE); }, wxID_CLOSE);
  root->Add(btns, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, 10);

  SetSizer(root);
  CentreOnParent();
}
