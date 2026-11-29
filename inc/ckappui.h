// RetroCamKey: remaps the multimedia key (scancode 0xBA) to the camera key
// (0xE2 half press / focus, 0xE3 full press / shutter) by injecting raw events.
#ifndef CKAPPUI_H
#define CKAPPUI_H
#include <aknapp.h>
#include <akndoc.h>
#include <aknappui.h>
#include <coecntrl.h>
#include <w32std.h>
#include <f32file.h>

const TUid KUidRetroCamKey = { 0xE7A3D5F1 };
const TInt KCkSrcScan     = 0xBA;   // multimedia key (only key ever captured in normal use)
const TInt KCkFocusScan   = 0xE2;   // camera key half press
const TInt KCkShutterScan = 0xE3;   // camera key full press
const TUint KCkDefCamUid  = 0x101FFA86; // stock S60 3rd Camera app
const TInt KCkLines = 10;
class CCkAppUi;

class CCkApplication : public CAknApplication
    {
private:
    CApaDocument* CreateDocumentL();
    TUid AppDllUid() const;
    };

class CCkDocument : public CAknDocument
    {
public:
    CCkDocument(CEikApplication& aApp) : CAknDocument(aApp) {}
private:
    CEikAppUi* CreateAppUiL();
    };

class CCkControl : public CCoeControl
    {
public:
    void ConstructL(const TRect& aRect);
    ~CCkControl();
    void SetLine(TInt aIdx, const TDesC& aText);
    TKeyResponse OfferKeyEventL(const TKeyEvent& aKey, TEventCode aType);
private:
    void Draw(const TRect& aRect) const;
    void SizeChanged();
    TBuf<48> iLines[KCkLines];
    };

class CCkAppUi : public CAknAppUi
    {
public:
    void ConstructL();
    ~CCkAppUi();
private:
    // CAknAppUi
    void HandleCommandL(TInt aCommand);
    void HandleWsEventL(const TWsEvent& aEvent, CCoeControl* aDestination);
    void DynInitMenuPaneL(TInt aResourceId, CEikMenuPane* aMenuPane);

    // remap
    void SrcDown();
    void SrcUp();
    void HoldFired();
    void ReleaseHeld();
    void Inject(TRawEvent::TType aType, TInt aScan);
    static TInt HoldCb(TAny* aPtr);

    // capture / foreground
    void CheckForeground(TBool aForce);
    void UpdateCapture();
    void CaptureOn();
    void CaptureOff();

    // tests
    void StartTest(TBool aShutter);
    void TestSeen(TInt aScan);
    void EndTest();
    static TInt TestCb(TAny* aPtr);

    // settings, log, UI
    void LoadSettings();
    void SaveSettings();
    void OpenLog();
    void Log(const TDesC& aLine);
    void Refresh();
    void SetLast(const TDesC& aText);
    void ApplyCba();
    void HideToBackground();
    void HoldQueryL();

    CCkControl* iControl;
    RFs iFs;
    RFile iLogFile;
    TBool iLogOpen;

    // settings
    TBool iEnabled;
    TInt iHoldMs;
    TBool iCamOnly;
    TBool iBackground;
    TUint iCamUid;
    TBuf<32> iCamCaption;

    // capture state
    TInt32 iCapHandle;
    TBool iCaptured;
    TInt iOwnWg;
    TInt iFgWg;
    TBool iCamFg;
    TUint iFgUid;
    TBuf<24> iFgCaption;
    TUint iLastOtherUid;
    TBuf<24> iLastOtherCaption;

    // remap state
    TBool iHeld;
    TBool iShutterSent;
    CPeriodic* iHoldTimer;

    // test state
    CPeriodic* iTestTimer;
    TBool iTestActive;
    TBool iTestShutter;
    TInt32 iTestCap[2];
    TBool iTestSeen[2];

    TBuf<48> iLast;
    };
#endif
