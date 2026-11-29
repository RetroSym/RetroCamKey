#include <avkon.hrh>
#include <avkon.rsg>
#include <aknquerydialog.h>
#include <aknutils.h>
#include <eikenv.h>
#include <eikbtgpc.h>
#include <eikmenup.h>
#include <apgwgnam.h>
#include <apgtask.h>
#include <e32keys.h>
#include <retrocamkey.rsg>
#include "retrocamkey.hrh"
#include "ckappui.h"

_LIT(KCkLogE, "E:\\retrocamkey_log.txt");
_LIT(KCkLogC, "C:\\retrocamkey_log.txt");
_LIT(KCkIniName, "retrocamkey.ini");
_LIT(KCkDefCaption, "Camera");
const TInt KCkMinHold = 300;
const TInt KCkMaxHold = 1500;
const TInt KCkDefHold = 600;
const TInt KCkTestWait = 1500000;     // us to wait for an injected test event to come back
const TInt KCkLogMax = 65536;         // log is truncated on start when bigger

// ---------------------------------------------------------------- control
void CCkControl::ConstructL(const TRect& aRect)
    {
    CreateWindowL();
    SetRect(aRect);
    ActivateL();
    }
CCkControl::~CCkControl() {}

void CCkControl::SetLine(TInt aIdx, const TDesC& aText)
    {
    if (aIdx < 0 || aIdx >= KCkLines) return;
    iLines[aIdx].Copy(aText.Left(iLines[aIdx].MaxLength()));
    }

void CCkControl::SizeChanged() { DrawDeferred(); }

TKeyResponse CCkControl::OfferKeyEventL(const TKeyEvent& /*aKey*/, TEventCode /*aType*/)
    {
    return EKeyWasNotConsumed;   // no keystrokes are recorded or used here
    }

void CCkControl::Draw(const TRect& aRect) const
    {
    CWindowGc& gc = SystemGc();
    gc.SetBrushStyle(CGraphicsContext::ESolidBrush);
    gc.SetBrushColor(KRgbWhite);
    gc.Clear(aRect);
    const CFont* font = AknLayoutUtils::FontFromId(EAknLogicalFontSecondaryFont);
    gc.UseFont(font);
    TInt h = font->HeightInPixels() + 5;
    TInt y = Rect().iTl.iY + h;
    for (TInt i = 0; i < KCkLines; ++i)
        {
        gc.SetPenColor(i == 0 ? KRgbDarkBlue : (i == KCkLines - 1 ? KRgbDarkRed : KRgbBlack));
        gc.DrawText(iLines[i], TPoint(Rect().iTl.iX + 3, y));
        y += h;
        }
    gc.DiscardFont();
    }

// ---------------------------------------------------------------- app ui
void CCkAppUi::ConstructL()
    {
    BaseConstructL(EAknEnableSkin);
    User::LeaveIfError(iFs.Connect());
    LoadSettings();
    OpenLog();
    Log(_L("start v" CK_VERSION));

    iControl = new (ELeave) CCkControl;
    iControl->ConstructL(ClientRect());
    AddToStackL(iControl);

    iHoldTimer = CPeriodic::NewL(CActive::EPriorityHigh);
    iTestTimer = CPeriodic::NewL(CActive::EPriorityStandard);
    iTestCap[0] = iTestCap[1] = -1;

    RWindowGroup& wg = iCoeEnv->RootWin();
    iOwnWg = wg.Identifier();
    wg.EnableFocusChangeEvents();
    wg.EnableGroupChangeEvents();

    ApplyCba();
    SetLast(_L("Ready"));
    Log(iEnabled ? _L("remap enabled") : _L("remap disabled"));
    CheckForeground(ETrue);
    }

CCkAppUi::~CCkAppUi()
    {
    ReleaseHeld();      // never leave an injected camera key down
    CaptureOff();
    EndTest();
    delete iHoldTimer;
    delete iTestTimer;
    Log(_L("exit"));
    if (iLogOpen) iLogFile.Close();
    iFs.Close();
    if (iControl) { RemoveFromStack(iControl); delete iControl; }
    }

// ---------------------------------------------------------------- events
void CCkAppUi::HandleWsEventL(const TWsEvent& aEvent, CCoeControl* aDestination)
    {
    TInt type = aEvent.Type();
    if (type == EEventKeyDown || type == EEventKeyUp || type == EEventKey)
        {
        TInt sc = aEvent.Key()->iScanCode;
        // Test injections: e2/e3 are captured only while a test runs, then released,
        // so injected focus/shutter events are never re-captured during normal use.
        if (iTestActive && (sc == KCkFocusScan || sc == KCkShutterScan))
            {
            if (type == EEventKeyDown) TestSeen(sc);
            return;
            }
        // The only key captured in normal use is the multimedia key.
        if (sc == KCkSrcScan && iCaptured)
            {
            if (type == EEventKeyDown) SrcDown();
            else if (type == EEventKeyUp) SrcUp();
            return;
            }
        }
    else if (type == EEventFocusGroupChanged || type == EEventWindowGroupsChanged)
        {
        CheckForeground(EFalse);
        }
    CAknAppUi::HandleWsEventL(aEvent, aDestination);
    }

// ---------------------------------------------------------------- remap
void CCkAppUi::Inject(TRawEvent::TType aType, TInt aScan)
    {
    RWsSession& ws = iCoeEnv->WsSession();
    TRawEvent ev;
    ev.Set(aType, aScan);
    ws.SimulateRawEvent(ev);
    ws.Flush();
    TBuf<40> b;
    b.Format(_L("inject %02x %s"), aScan, aType == TRawEvent::EKeyDown ? _S("down") : _S("up"));
    Log(b);
    }

void CCkAppUi::SrcDown()
    {
    if (iHeld) return;           // ignore a second down without an up
    iHeld = ETrue;
    iShutterSent = EFalse;
    Inject(TRawEvent::EKeyDown, KCkFocusScan);
    iHoldTimer->Cancel();
    iHoldTimer->Start(iHoldMs * 1000, iHoldMs * 1000, TCallBack(HoldCb, this));
    SetLast(_L("Focus (half press)"));
    }

TInt CCkAppUi::HoldCb(TAny* aPtr)
    {
    static_cast<CCkAppUi*>(aPtr)->HoldFired();
    return 0;
    }

void CCkAppUi::HoldFired()
    {
    iHoldTimer->Cancel();
    if (!iHeld || iShutterSent) return;
    iShutterSent = ETrue;
    Inject(TRawEvent::EKeyDown, KCkShutterScan);
    SetLast(_L("Shutter (full press)"));
    }

void CCkAppUi::SrcUp()
    {
    if (!iHeld) return;
    ReleaseHeld();
    SetLast(_L("Released"));
    }

void CCkAppUi::ReleaseHeld()
    {
    if (iHoldTimer) iHoldTimer->Cancel();
    if (!iHeld) return;
    if (iShutterSent) Inject(TRawEvent::EKeyUp, KCkShutterScan);
    Inject(TRawEvent::EKeyUp, KCkFocusScan);
    iHeld = EFalse;
    iShutterSent = EFalse;
    }

// ---------------------------------------------------------------- foreground / capture
static void CkReadWgName(RWsSession& aWs, TInt aWg, TUint& aUid, TDes& aCaption)
    {
    aUid = 0;
    aCaption.Zero();
    if (aWg <= 0) return;
    CApaWindowGroupName* n = NULL;
    TRAPD(err, { n = CApaWindowGroupName::NewLC(aWs, aWg); CleanupStack::Pop(n); });
    if (err != KErrNone || !n) return;
    aUid = n->AppUid().iUid;
    aCaption.Copy(n->Caption().Left(aCaption.MaxLength()));
    delete n;
    }

void CCkAppUi::CheckForeground(TBool aForce)
    {
    RWsSession& ws = iCoeEnv->WsSession();
    TInt wg = ws.GetFocusWindowGroup();
    if (!aForce && wg == iFgWg) return;
    iFgWg = wg;
    CkReadWgName(ws, wg, iFgUid, iFgCaption);
    if (wg != iOwnWg && iFgUid != 0)
        {
        iLastOtherUid = iFgUid;
        iLastOtherCaption.Copy(iFgCaption);
        }
    TBool cam = (iFgUid != 0 && iFgUid == iCamUid) ||
                (iCamCaption.Length() > 0 && iFgCaption.Length() > 0 &&
                 iFgCaption.CompareF(iCamCaption) == 0);
    if (cam != iCamFg || aForce)
        {
        iCamFg = cam;
        Log(cam ? _L("camera foreground") : _L("camera not foreground"));
        }
    UpdateCapture();
    Refresh();
    }

void CCkAppUi::UpdateCapture()
    {
    TBool want = iEnabled && (!iCamOnly || iCamFg);
    if (want) CaptureOn();
    else { ReleaseHeld(); CaptureOff(); }
    }

void CCkAppUi::CaptureOn()
    {
    if (iCaptured) return;
    TInt32 h = iCoeEnv->RootWin().CaptureKeyUpAndDowns(KCkSrcScan, 0, 0, KMaxTInt);
    if (h < 0)
        {
        TBuf<40> b; b.Format(_L("capture failed %d"), h);
        Log(b); SetLast(b);
        return;
        }
    iCapHandle = h;
    iCaptured = ETrue;
    Log(_L("capture on"));
    }

void CCkAppUi::CaptureOff()
    {
    if (!iCaptured) return;
    iCoeEnv->RootWin().CancelCaptureKeyUpAndDowns(iCapHandle);
    iCaptured = EFalse;
    Log(_L("capture off"));
    }

// ---------------------------------------------------------------- tests
void CCkAppUi::StartTest(TBool aShutter)
    {
    if (iTestActive) return;
    RWindowGroup& wg = iCoeEnv->RootWin();
    iTestShutter = aShutter;
    iTestSeen[0] = iTestSeen[1] = EFalse;
    iTestCap[0] = wg.CaptureKeyUpAndDowns(KCkFocusScan, 0, 0, KMaxTInt);
    iTestCap[1] = aShutter ? wg.CaptureKeyUpAndDowns(KCkShutterScan, 0, 0, KMaxTInt) : -1;
    iTestActive = ETrue;
    Log(aShutter ? _L("test shutter") : _L("test focus"));
    Inject(TRawEvent::EKeyDown, KCkFocusScan);
    if (aShutter)
        {
        Inject(TRawEvent::EKeyDown, KCkShutterScan);
        Inject(TRawEvent::EKeyUp, KCkShutterScan);
        }
    Inject(TRawEvent::EKeyUp, KCkFocusScan);
    SetLast(_L("Test: waiting..."));
    iTestTimer->Cancel();
    iTestTimer->Start(KCkTestWait, KCkTestWait, TCallBack(TestCb, this));
    }

void CCkAppUi::TestSeen(TInt aScan)
    {
    if (aScan == KCkFocusScan) iTestSeen[0] = ETrue;
    if (aScan == KCkShutterScan) iTestSeen[1] = ETrue;
    }

TInt CCkAppUi::TestCb(TAny* aPtr)
    {
    CCkAppUi* self = static_cast<CCkAppUi*>(aPtr);
    TBool shutter = self->iTestShutter;
    TBool f = self->iTestSeen[0], s = self->iTestSeen[1];
    self->EndTest();
    TBuf<48> b;
    if (shutter)
        b.Format(_L("Test: e2 %s, e3 %s"), f ? _S("OK") : _S("DROPPED"), s ? _S("OK") : _S("DROPPED"));
    else
        b.Format(_L("Test: e2 %s"), f ? _S("ACCEPTED") : _S("DROPPED"));
    self->Log(b);
    self->SetLast(b);
    return 0;
    }

void CCkAppUi::EndTest()
    {
    if (iTestTimer) iTestTimer->Cancel();
    if (!iTestActive) return;
    RWindowGroup& wg = iCoeEnv->RootWin();
    for (TInt i = 0; i < 2; ++i)
        {
        if (iTestCap[i] >= 0) wg.CancelCaptureKeyUpAndDowns(iTestCap[i]);
        iTestCap[i] = -1;
        }
    iTestActive = EFalse;
    }

// ---------------------------------------------------------------- settings
static TBool CkIniPath(RFs& aFs, TFileName& aPath)
    {
    aFs.CreatePrivatePath(EDriveC);
    TFileName p;
    if (aFs.PrivatePath(p) != KErrNone) return EFalse;
    aPath.Copy(_L("C:"));
    aPath.Append(p);
    aPath.Append(KCkIniName);
    return ETrue;
    }

void CCkAppUi::LoadSettings()
    {
    iEnabled = ETrue;
    iHoldMs = KCkDefHold;
    iCamOnly = ETrue;
    iBackground = ETrue;
    iCamUid = KCkDefCamUid;
    iCamCaption.Copy(KCkDefCaption);

    TFileName path;
    if (!CkIniPath(iFs, path)) return;
    RFile f;
    if (f.Open(iFs, path, EFileRead | EFileShareReadersOnly) != KErrNone) return;
    TBuf8<512> buf;
    TInt err = f.Read(buf);
    f.Close();
    if (err != KErrNone) return;

    TPtrC8 rest(buf);
    while (rest.Length() > 0)
        {
        TInt nl = rest.Locate('\n');
        TPtrC8 line = nl >= 0 ? rest.Left(nl) : rest;
        rest.Set(nl >= 0 ? rest.Mid(nl + 1) : TPtrC8());
        if (line.Length() > 0 && line[line.Length() - 1] == '\r') line.Set(line.Left(line.Length() - 1));
        TInt eq = line.Locate('=');
        if (eq <= 0) continue;
        TPtrC8 key = line.Left(eq);
        TPtrC8 val = line.Mid(eq + 1);
        TLex8 lex(val);
        if (key == _L8("enabled"))         { TInt v; if (lex.Val(v) == KErrNone) iEnabled = v != 0; }
        else if (key == _L8("hold"))       { TInt v; if (lex.Val(v) == KErrNone) iHoldMs = v; }
        else if (key == _L8("camonly"))    { TInt v; if (lex.Val(v) == KErrNone) iCamOnly = v != 0; }
        else if (key == _L8("background")) { TInt v; if (lex.Val(v) == KErrNone) iBackground = v != 0; }
        else if (key == _L8("camuid"))     { TUint v; if (lex.Val(v, EHex) == KErrNone) iCamUid = v; }
        else if (key == _L8("camcaption")) { iCamCaption.Copy(val.Left(iCamCaption.MaxLength())); }
        }
    if (iHoldMs < KCkMinHold) iHoldMs = KCkMinHold;
    if (iHoldMs > KCkMaxHold) iHoldMs = KCkMaxHold;
    }

void CCkAppUi::SaveSettings()
    {
    TFileName path;
    if (!CkIniPath(iFs, path)) return;
    RFile f;
    if (f.Replace(iFs, path, EFileWrite) != KErrNone) return;
    TBuf8<256> b;
    TBuf8<32> cap; cap.Copy(iCamCaption);
    b.Format(_L8("enabled=%d\r\nhold=%d\r\ncamonly=%d\r\nbackground=%d\r\ncamuid=%08x\r\ncamcaption=%S\r\n"),
             iEnabled ? 1 : 0, iHoldMs, iCamOnly ? 1 : 0, iBackground ? 1 : 0, iCamUid, &cap);
    f.Write(b);
    f.Close();
    }

// ---------------------------------------------------------------- log (state changes only)
void CCkAppUi::OpenLog()
    {
    iLogOpen = EFalse;
    TInt err = iLogFile.Open(iFs, KCkLogE, EFileWrite | EFileShareAny);
    if (err == KErrNotFound) err = iLogFile.Create(iFs, KCkLogE, EFileWrite | EFileShareAny);
    if (err != KErrNone)
        {
        err = iLogFile.Open(iFs, KCkLogC, EFileWrite | EFileShareAny);
        if (err == KErrNotFound) err = iLogFile.Create(iFs, KCkLogC, EFileWrite | EFileShareAny);
        }
    if (err != KErrNone) return;
    TInt size = 0;
    iLogFile.Size(size);
    if (size > KCkLogMax) iLogFile.SetSize(0);
    TInt pos = 0;
    iLogFile.Seek(ESeekEnd, pos);
    iLogOpen = ETrue;
    }

void CCkAppUi::Log(const TDesC& aLine)
    {
    if (!iLogOpen) return;
    TTime now; now.HomeTime();
    TBuf<24> t;
    TRAPD(err, now.FormatL(t, _L("%H%:1%T%:2%S")));
    if (err != KErrNone) t.Zero();
    TBuf8<120> b;
    b.Copy(t);
    b.Append(_L8(" "));
    TBuf8<96> l; l.Copy(aLine.Left(96));
    b.Append(l);
    b.Append(_L8("\r\n"));
    iLogFile.Write(b);
    iLogFile.Flush();
    }

// ---------------------------------------------------------------- UI
void CCkAppUi::SetLast(const TDesC& aText)
    {
    iLast.Copy(aText.Left(iLast.MaxLength()));
    Refresh();
    }

void CCkAppUi::Refresh()
    {
    if (!iControl) return;
    TBuf<48> b;
    iControl->SetLine(0, _L("RetroCamKey v" CK_VERSION));
    b.Format(_L("Remap: %s"), iEnabled ? _S("ON") : _S("OFF"));                   iControl->SetLine(1, b);
    b.Format(_L("Hold for shutter: %d ms"), iHoldMs);                     iControl->SetLine(2, b);
    b.Format(_L("Only in Camera: %s"), iCamOnly ? _S("ON") : _S("OFF"));          iControl->SetLine(3, b);
    b.Format(_L("Run in background: %s"), iBackground ? _S("ON") : _S("OFF"));    iControl->SetLine(4, b);
    b.Format(_L("Key capture: %s"), iCaptured ? _S("active") : _S("released"));   iControl->SetLine(5, b);
    b.Format(_L("Camera foreground: %s"), iCamFg ? _S("yes") : _S("no"));         iControl->SetLine(6, b);
    b.Format(_L("Camera: 0x%08x %S"), iCamUid, &iCamCaption);             iControl->SetLine(7, b);
    b.Format(_L("Last app: 0x%08x %S"), iLastOtherUid, &iLastOtherCaption); iControl->SetLine(8, b);
    iControl->SetLine(9, iLast);
    iControl->DrawDeferred();
    }

void CCkAppUi::ApplyCba()
    {
    CEikButtonGroupContainer* cba = Cba();
    if (!cba) return;
    TRAP_IGNORE(cba->SetCommandSetL(iBackground ? R_CK_CBA_HIDE : R_CK_CBA_EXIT));
    cba->DrawDeferred();
    }

void CCkAppUi::HideToBackground()
    {
    TApaTask task(iCoeEnv->WsSession());
    task.SetWgId(iOwnWg);
    task.SendToBackground();
    Log(_L("hidden to background"));
    }

void CCkAppUi::HoldQueryL()
    {
    TInt v = iHoldMs;
    CAknNumberQueryDialog* dlg = CAknNumberQueryDialog::NewL(v);
    dlg->PrepareLC(R_CK_HOLDQUERY);
    if (!dlg->RunLD()) return;
    if (v < KCkMinHold) v = KCkMinHold;
    if (v > KCkMaxHold) v = KCkMaxHold;
    iHoldMs = v;
    SaveSettings();
    TBuf<32> b; b.Format(_L("hold time %d ms"), v);
    Log(b);
    SetLast(b);
    }

void CCkAppUi::DynInitMenuPaneL(TInt aResourceId, CEikMenuPane* aMenuPane)
    {
    if (aResourceId != R_CK_MENU) return;
    aMenuPane->SetItemTextL(ECkCmdToggle, iEnabled ? _L("Disable remap") : _L("Enable remap"));
    aMenuPane->SetItemTextL(ECkCmdCamOnly, iCamOnly ? _L("Only in Camera: ON") : _L("Only in Camera: OFF"));
    aMenuPane->SetItemTextL(ECkCmdBackground,
        iBackground ? _L("Run in background: ON") : _L("Run in background: OFF"));
    }

void CCkAppUi::HandleCommandL(TInt aCommand)
    {
    switch (aCommand)
        {
        case ECkCmdToggle:
            iEnabled = !iEnabled;
            SaveSettings();
            Log(iEnabled ? _L("remap enabled") : _L("remap disabled"));
            UpdateCapture();
            SetLast(iEnabled ? _L("Remap enabled") : _L("Remap disabled"));
            break;
        case ECkCmdHold:
            HoldQueryL();
            break;
        case ECkCmdCamOnly:
            iCamOnly = !iCamOnly;
            SaveSettings();
            Log(iCamOnly ? _L("camera-only on") : _L("camera-only off"));
            CheckForeground(ETrue);
            SetLast(iCamOnly ? _L("Only in Camera ON") : _L("Only in Camera OFF"));
            break;
        case ECkCmdBackground:
            iBackground = !iBackground;
            SaveSettings();
            ApplyCba();
            SetLast(iBackground ? _L("Right key hides") : _L("Right key exits"));
            break;
        case ECkCmdLearn:
            if (iLastOtherUid == 0) { SetLast(_L("Open Camera first")); break; }
            iCamUid = iLastOtherUid;
            SaveSettings();
            { TBuf<40> b; b.Format(_L("camera uid set 0x%08x"), iCamUid); Log(b); SetLast(b); }
            CheckForeground(ETrue);
            break;
        case ECkCmdTestFocus:   StartTest(EFalse); break;
        case ECkCmdTestShutter: StartTest(ETrue); break;
        case ECkCmdHide:        HideToBackground(); break;
        case EAknSoftkeyExit:
        case EAknCmdExit:
        case EEikCmdExit:
            Exit();
            break;
        default:
            break;
        }
    }
