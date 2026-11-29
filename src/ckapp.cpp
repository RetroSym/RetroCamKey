#include <eikstart.h>
#include "ckappui.h"

CApaDocument* CCkApplication::CreateDocumentL() { return new (ELeave) CCkDocument(*this); }
TUid CCkApplication::AppDllUid() const { return KUidRetroCamKey; }
CEikAppUi* CCkDocument::CreateAppUiL() { return new (ELeave) CCkAppUi; }

LOCAL_C CApaApplication* NewApplication() { return new CCkApplication; }
GLDEF_C TInt E32Main() { return EikStart::RunApplication(NewApplication); }
