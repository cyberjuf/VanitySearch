#ifndef VANITY_APP_H
#define VANITY_APP_H

#include <wx/wx.h>
#include "../SECP256k1.h"

class VanityApp : public wxApp {
public:
  virtual bool OnInit() override;
  virtual int OnExit() override;

  Secp256K1 *GetSecp() { return secp; }

private:
  Secp256K1 *secp = nullptr;
};

wxDECLARE_APP(VanityApp);

#endif // VANITY_APP_H
