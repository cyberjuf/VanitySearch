#include "VanityApp.h"
#include "MainFrame.h"
#include "../Timer.h"
#include "../Random.h"

wxIMPLEMENT_APP(VanityApp);

bool VanityApp::OnInit() {
  if (!wxApp::OnInit()) {
    return false;
  }

  SetAppName("VanitySearchGUI");
  SetVendorName("VanitySearch");

  Timer::Init();
  rseed(Timer::getSeed32());

  secp = new Secp256K1();
  secp->Init();

  MainFrame *frame = new MainFrame(secp);
  frame->Show(true);
  SetTopWindow(frame);

  return true;
}

int VanityApp::OnExit() {
  delete secp;
  secp = nullptr;
  return wxApp::OnExit();
}
