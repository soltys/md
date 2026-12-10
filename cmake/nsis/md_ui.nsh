; md installer look: one borderless page area in md's own colours (GitHub-like
; dark / light, the same as md's preview and title bar), Roboto from md's
; fonts, md's icon, flat rounded buttons and check boxes, a thin accent
; progress bar. Follows the Windows app theme (light / dark).
;
; How: every control of the stock NSIS window (buttons, lines, branding) is
; hidden and the page area is stretched over the whole client area; each page
; then draws its own header, body and footer with nsDialogs. The footer
; buttons are labels (SS_NOTIFY) that step the wizard with
; WM_NOTIFY_OUTER_NEXT, so Enter (Next) and Esc (Cancel) still work.
;
; Layout is in logical pixels of a 600 x 420 client area, scaled by the
; system DPI.

!include "LogicLib.nsh"
!include "nsDialogs.nsh"
!include "WinMessages.nsh"

; Colours, from md's src/theme.h (THEME_DARK / THEME_LIGHT). SetCtlColors
; takes them at compile time, so every use picks one of the two sets.
!define D_BG     0D1117
!define D_SURF   161B22 ; md's title bar (code_bg)
!define D_RULE   30363D
!define D_TEXT   E6EDF3
!define D_MUTED  9DA7B3
!define D_ACC    478BE6
!define D_ACCH   6CA4F0
!define D_ONACC  FFFFFF
!define D_BTN    21262D
!define D_BTNH   30363D
!define D_BOX    6E7681
!define L_BG     FFFFFF
!define L_SURF   F6F8FA
!define L_RULE   D1D9E0
!define L_TEXT   1F2328
!define L_MUTED  59636E
!define L_ACC    0969DA
!define L_ACCH   0757BA
!define L_ONACC  FFFFFF
!define L_BTN    E6EAEF
!define L_BTNH   D5DBE1
!define L_BOX    8C959F
; The same as COLORREF (0x00BBGGRR) for the title bar and the progress bar.
!define D_SURF_REF 0x00221B16
!define D_TEXT_REF 0x00F3EDE6
!define D_ACC_REF  0x00E68B47
!define D_RULE_REF 0x003D3630
!define L_SURF_REF 0x00FAF8F6
!define L_TEXT_REF 0x0028231F
!define L_ACC_REF  0x00DA6909
!define L_RULE_REF 0x00E0D9D1

!define MD_LW 600
!define MD_LH 420
!define MD_CHECK "${U+E73E}" ; CheckMark in Segoe MDL2 Assets / Segoe Fluent Icons

Var mdLight
Var mdDpi
Var mdW
Var mdH
Var mdFace
Var mdFaceMed
Var mdWeightMed
Var mdFontsAdded
Var mdFontBody
Var mdFontSmall
Var mdFontHead
Var mdFontTitle
Var mdFontBtn
Var mdFontGlyph
Var mdHIcon
Var mdIconPx
Var mdDlg
Var mdPage
Var mdEdit
Var mdBtnPri
Var mdBtnSec
Var mdBtnAlt
Var mdHover
Var mdHdrTitle
Var mdHdrSub
Var mdFooterNote
Var mdBtnPriText
Var mdBtnSecText
Var mdTgO1
Var mdTgO2
Var mdTgO3
Var mdTgO4
Var mdTgO5
Var mdTgI1
Var mdTgI2
Var mdTgI3
Var mdTgI4
Var mdTgI5

!macro MD_COLORS h fg bg
  ${If} $mdLight = 1
    SetCtlColors ${h} ${L_${fg}} ${L_${bg}}
  ${Else}
    SetCtlColors ${h} ${D_${fg}} ${D_${bg}}
  ${EndIf}
!macroend

!macro MD_SCALE out v
  IntOp ${out} ${v} * $mdDpi
  IntOp ${out} ${out} / 96
!macroend

; nsDialogs control at logical x y w h. Uses $R6-$R9.
!macro MD_CREATE out class style x y w h text
  !insertmacro MD_SCALE $R6 ${x}
  !insertmacro MD_SCALE $R7 ${y}
  !insertmacro MD_SCALE $R8 ${w}
  !insertmacro MD_SCALE $R9 ${h}
  nsDialogs::CreateControl ${class} ${style} 0 $R6 $R7 $R8 $R9 `${text}`
  Pop ${out}
!macroend

; Static text (or a plain coloured block when text is ""). extra: more SS_ styles.
!macro MD_LABEL out x y w h text font fg bg extra
  !insertmacro MD_CREATE ${out} STATIC "${DEFAULT_STYLES}|0x180|${extra}" ${x} ${y} ${w} ${h} `${text}`
  !insertmacro MD_COLORS ${out} ${fg} ${bg}
  SendMessage ${out} ${WM_SETFONT} ${font} 1
!macroend

!macro MD_EDIT out x y w h text
  !insertmacro MD_CREATE ${out} EDIT "${DEFAULT_STYLES}|${WS_TABSTOP}|${ES_AUTOHSCROLL}" ${x} ${y} ${w} ${h} `${text}`
  !insertmacro MD_COLORS ${out} TEXT SURF
  SendMessage ${out} ${WM_SETFONT} $mdFontBody 1
!macroend

; Rounded corners (logical w h radius). Uses $R6-$R9.
!macro MD_ROUND h w hh r
  !insertmacro MD_SCALE $R6 ${w}
  !insertmacro MD_SCALE $R7 ${hh}
  !insertmacro MD_SCALE $R8 ${r}
  IntOp $R6 $R6 + 1
  IntOp $R7 $R7 + 1
  IntOp $R8 $R8 * 2
  System::Call 'gdi32::CreateRoundRectRgn(i 0, i 0, i R6, i R7, i R8, i R8) p .R9'
  System::Call 'user32::SetWindowRgn(p ${h}, p R9, i 1)'
!macroend

; Behind its siblings (background blocks).
!macro MD_TO_BOTTOM h
  System::Call 'user32::SetWindowPos(p ${h}, p 1, i 0, i 0, i 0, i 0, i 0x13)'
!macroend

; Flat button: a centred label that reacts to clicks and hover.
!macro MD_BUTTON out x y w h text callback
  !insertmacro MD_CREATE ${out} STATIC "${DEFAULT_STYLES}|0x381" ${x} ${y} ${w} ${h} `${text}`
  SendMessage ${out} ${WM_SETFONT} $mdFontBtn 1
  !insertmacro MD_ROUND ${out} ${w} ${h} 6
  ${NSD_OnClick} ${out} ${callback}
  StrCpy $R3 ${out}
  Call ${MD_UN}mdPaintButton
!macroend

; Check box n (1-5, state in $mdOpt<n>): a rounded box with a check mark and
; its text; a click on either toggles it.
!macro MD_TOGGLE n x y text
  !define /math _MD_X2 ${x} + 2
  !define /math _MD_Y2 ${y} + 2
  !define /math _MD_XT ${x} + 30
  !define /math _MD_YT ${y} - 3
  !insertmacro MD_CREATE $mdTgI${n} STATIC "${DEFAULT_STYLES}|0x381" ${_MD_X2} ${_MD_Y2} 16 16 ""
  SendMessage $mdTgI${n} ${WM_SETFONT} $mdFontGlyph 1
  !insertmacro MD_ROUND $mdTgI${n} 16 16 3
  !insertmacro MD_CREATE $mdTgO${n} STATIC "${DEFAULT_STYLES}|0x180" ${x} ${y} 20 20 ""
  !insertmacro MD_ROUND $mdTgO${n} 20 20 5
  !insertmacro MD_TO_BOTTOM $mdTgO${n}
  !insertmacro MD_LABEL $R5 ${_MD_XT} ${_MD_YT} 530 26 `${text}` $mdFontBody TEXT BG 0x200
  nsDialogs::SetUserData $mdTgI${n} ${n}
  nsDialogs::SetUserData $mdTgO${n} ${n}
  nsDialogs::SetUserData $R5 ${n}
  ${NSD_OnClick} $mdTgI${n} ${MD_UN}mdToggleClick
  ${NSD_OnClick} $mdTgO${n} ${MD_UN}mdToggleClick
  ${NSD_OnClick} $R5 ${MD_UN}mdToggleClick
  StrCpy $R0 ${n}
  Call ${MD_UN}mdPaintToggle
  !undef _MD_X2
  !undef _MD_Y2
  !undef _MD_XT
  !undef _MD_YT
!macroend

; Everything below exists twice: for the installer ("") and the uninstaller ("un.").
!macro MD_UI un
!define MD_UN "${un}"

Function ${un}mdInit
  StrCpy $mdFace "Segoe UI"
  StrCpy $mdFaceMed "Segoe UI"
  StrCpy $mdWeightMed 600
  StrCpy $mdFontsAdded 0
  ${IfNot} ${Silent}
    InitPluginsDir
    File "/oname=$PLUGINSDIR\md.ico" "${MD_ICON}"
    File "/oname=$PLUGINSDIR\Roboto-Regular.ttf" "${MD_FONT_REGULAR}"
    File "/oname=$PLUGINSDIR\Roboto-Medium.ttf" "${MD_FONT_MEDIUM}"
    ; Private to this process: nothing is installed system-wide.
    System::Call 'gdi32::AddFontResourceExW(w "$PLUGINSDIR\Roboto-Regular.ttf", i 0x10, p 0) i .r0'
    System::Call 'gdi32::AddFontResourceExW(w "$PLUGINSDIR\Roboto-Medium.ttf", i 0x10, p 0) i .r1'
    ${If} $0 > 0
    ${AndIf} $1 > 0
      StrCpy $mdFace "Roboto"
      StrCpy $mdFaceMed "Roboto Medium"
      StrCpy $mdWeightMed 400
      StrCpy $mdFontsAdded 1
    ${EndIf}
  ${EndIf}
FunctionEnd

Function ${un}mdInitWindow
  ; Light or dark, like Windows apps.
  ClearErrors
  ReadRegDWORD $0 HKCU "Software\Microsoft\Windows\CurrentVersion\Themes\Personalize" "AppsUseLightTheme"
  ${If} ${Errors}
    StrCpy $mdLight 1
  ${ElseIf} $0 = 0
    StrCpy $mdLight 0
  ${Else}
    StrCpy $mdLight 1
  ${EndIf}

  StrCpy $0 0
  System::Call 'user32::GetDpiForWindow(p $HWNDPARENT) i .r0'
  ${If} $0 < 96
    System::Call 'user32::GetDC(p 0) p .r1'
    System::Call 'gdi32::GetDeviceCaps(p r1, i 90) i .r0'
    System::Call 'user32::ReleaseDC(p 0, p r1)'
  ${EndIf}
  ${If} $0 < 96
    StrCpy $0 96
  ${EndIf}
  StrCpy $mdDpi $0

  CreateFont $mdFontBody $mdFace 10 400
  CreateFont $mdFontSmall $mdFace 9 400
  CreateFont $mdFontHead $mdFaceMed 16 $mdWeightMed
  CreateFont $mdFontTitle $mdFaceMed 22 $mdWeightMed
  CreateFont $mdFontBtn $mdFaceMed 10 $mdWeightMed
  CreateFont $mdFontGlyph "Segoe MDL2 Assets" 9 400

  ; Window size: client area MD_LW x MD_LH, centred on the work area.
  System::Call '*(i, i, i, i) p .r8'
  System::Call 'user32::GetWindowRect(p $HWNDPARENT, p r8)'
  System::Call '*$8(i .r0, i .r1, i .r2, i .r3)'
  System::Call 'user32::GetClientRect(p $HWNDPARENT, p r8)'
  System::Call '*$8(i .r9, i .r9, i .r4, i .r5)'
  IntOp $6 $2 - $0
  IntOp $6 $6 - $4
  IntOp $7 $3 - $1
  IntOp $7 $7 - $5
  !insertmacro MD_SCALE $mdW ${MD_LW}
  !insertmacro MD_SCALE $mdH ${MD_LH}
  IntOp $6 $6 + $mdW
  IntOp $7 $7 + $mdH
  System::Call 'user32::SystemParametersInfoW(i 0x30, i 0, p r8, i 0)'
  System::Call '*$8(i .r0, i .r1, i .r2, i .r3)'
  System::Free $8
  IntOp $2 $2 - $0
  IntOp $2 $2 - $6
  IntOp $2 $2 / 2
  IntOp $2 $2 + $0
  IntOp $3 $3 - $1
  IntOp $3 $3 - $7
  IntOp $3 $3 / 2
  IntOp $3 $3 + $1
  System::Call 'user32::SetWindowPos(p $HWNDPARENT, p 0, i r2, i r3, i r6, i r7, i 0x14)'

  ; The page area covers the whole client area.
  GetDlgItem $0 $HWNDPARENT 1018
  System::Call 'user32::SetWindowPos(p r0, p 0, i 0, i 0, i $mdW, i $mdH, i 0x14)'
  Call ${un}mdHideOuter
  !insertmacro MD_COLORS $HWNDPARENT TEXT BG

  ; Title bar in the header's colour, like md's own (Windows 11; dark mode
  ; from Windows 10 20H1).
  ${If} $mdLight = 0
    System::Call 'dwmapi::DwmSetWindowAttribute(p $HWNDPARENT, i 20, *i 1, i 4)'
    System::Call 'dwmapi::DwmSetWindowAttribute(p $HWNDPARENT, i 35, *i ${D_SURF_REF}, i 4)'
    System::Call 'dwmapi::DwmSetWindowAttribute(p $HWNDPARENT, i 36, *i ${D_TEXT_REF}, i 4)'
  ${Else}
    System::Call 'dwmapi::DwmSetWindowAttribute(p $HWNDPARENT, i 35, *i ${L_SURF_REF}, i 4)'
    System::Call 'dwmapi::DwmSetWindowAttribute(p $HWNDPARENT, i 36, *i ${L_TEXT_REF}, i 4)'
  ${EndIf}

  ; md's pixel-art icon at an exact size from the .ico (64 or 128), so it
  ; stays sharp.
  !insertmacro MD_SCALE $0 64
  ${If} $0 >= 128
    StrCpy $0 128
  ${Else}
    StrCpy $0 64
  ${EndIf}
  StrCpy $mdIconPx $0
  System::Call 'user32::LoadImageW(p 0, w "$PLUGINSDIR\md.ico", i 1, i r0, i r0, i 0x10) p .r1'
  StrCpy $mdHIcon $1
FunctionEnd

Function ${un}mdCleanup
  ${If} $mdFontsAdded = 1
    System::Call 'gdi32::DeleteObject(p $mdFontBody)'
    System::Call 'gdi32::DeleteObject(p $mdFontSmall)'
    System::Call 'gdi32::DeleteObject(p $mdFontHead)'
    System::Call 'gdi32::DeleteObject(p $mdFontTitle)'
    System::Call 'gdi32::DeleteObject(p $mdFontBtn)'
    System::Call 'gdi32::RemoveFontResourceExW(w "$PLUGINSDIR\Roboto-Regular.ttf", i 0x10, p 0)'
    System::Call 'gdi32::RemoveFontResourceExW(w "$PLUGINSDIR\Roboto-Medium.ttf", i 0x10, p 0)'
  ${EndIf}
  ${If} $mdHIcon != 0
  ${AndIf} $mdHIcon != ""
    System::Call 'user32::DestroyIcon(p $mdHIcon)'
  ${EndIf}
FunctionEnd

; Hide the stock window's own controls (NSIS shows some again on page changes).
Function ${un}mdHideOuter
  System::Call 'user32::GetWindow(p $HWNDPARENT, i 5) p .r0'
  ${DoWhile} $0 != 0
    System::Call 'user32::GetDlgCtrlID(p r0) i .r1'
    System::Call 'user32::GetClassNameW(p r0, w .r2, i 64)'
    ${If} $1 != 1018
    ${AndIf} $2 != "#32770"
      ShowWindow $0 ${SW_HIDE}
    ${EndIf}
    System::Call 'user32::GetWindow(p r0, i 2) p .r0'
  ${Loop}
FunctionEnd

Function ${un}mdPageBegin
  StrCpy $mdPage ""
  StrCpy $mdBtnPri 0
  StrCpy $mdBtnSec 0
  StrCpy $mdBtnAlt 0
  StrCpy $mdHover 0
  Call ${un}mdHideOuter
  nsDialogs::Create 1018
  Pop $mdDlg
  ${If} $mdDlg == error
    Abort
  ${EndIf}
  !insertmacro MD_COLORS $mdDlg TEXT BG
FunctionEnd

Function ${un}mdPageShow
  ${NSD_CreateTimer} ${un}mdHoverTick 50
  nsDialogs::Show
FunctionEnd

Function ${un}mdPageEnd
  ${NSD_KillTimer} ${un}mdHoverTick
FunctionEnd

; Header band in the title bar colour: icon, $mdHdrTitle, $mdHdrSub.
Function ${un}mdHeader
  !insertmacro MD_SCALE $0 64
  IntOp $0 $0 - $mdIconPx
  IntOp $0 $0 / 2
  !insertmacro MD_SCALE $1 28
  IntOp $0 $0 + $1
  !insertmacro MD_SCALE $1 88
  IntOp $1 $1 - $mdIconPx
  IntOp $1 $1 / 2
  nsDialogs::CreateControl STATIC "${DEFAULT_STYLES}|0x3" 0 $0 $1 $mdIconPx $mdIconPx ""
  Pop $2
  SendMessage $2 0x170 $mdHIcon 0 ; STM_SETICON
  !insertmacro MD_COLORS $2 TEXT SURF
  !insertmacro MD_LABEL $2 108 10 460 44 "$mdHdrTitle" $mdFontTitle TEXT SURF 0x200
  !insertmacro MD_LABEL $2 110 52 470 22 "$mdHdrSub" $mdFontBody MUTED SURF 0x4000
  !insertmacro MD_LABEL $2 0 88 ${MD_LW} 1 "" $mdFontSmall RULE RULE 0
  !insertmacro MD_LABEL $2 0 0 ${MD_LW} 88 "" $mdFontSmall SURF SURF 0
  !insertmacro MD_TO_BOTTOM $2
FunctionEnd

; Footer band: $mdFooterNote on the left, $mdBtnSecText / $mdBtnPriText buttons.
Function ${un}mdFooter
  !insertmacro MD_LABEL $2 0 355 ${MD_LW} 1 "" $mdFontSmall RULE RULE 0
  !insertmacro MD_LABEL $2 24 371 312 34 "$mdFooterNote" $mdFontSmall MUTED SURF 0x8200
  ${If} $mdBtnSecText != ""
    !insertmacro MD_BUTTON $mdBtnSec 344 371 104 34 "$mdBtnSecText" ${un}mdSecondaryClick
  ${EndIf}
  !insertmacro MD_BUTTON $mdBtnPri 456 371 120 34 "$mdBtnPriText" ${un}mdPrimaryClick
  !insertmacro MD_LABEL $2 0 356 ${MD_LW} 64 "" $mdFontSmall SURF SURF 0
  !insertmacro MD_TO_BOTTOM $2
FunctionEnd

; In: $R3 = button. Colours for its kind and hover state.
Function ${un}mdPaintButton
  ${If} $R3 == 0
    Return
  ${EndIf}
  ${If} $R3 == $mdBtnPri
    ${If} $R3 == $mdHover
      !insertmacro MD_COLORS $R3 ONACC ACCH
    ${Else}
      !insertmacro MD_COLORS $R3 ONACC ACC
    ${EndIf}
  ${Else}
    ${If} $R3 == $mdHover
      !insertmacro MD_COLORS $R3 TEXT BTNH
    ${Else}
      !insertmacro MD_COLORS $R3 TEXT BTN
    ${EndIf}
  ${EndIf}
  System::Call 'user32::InvalidateRect(p R3, p 0, i 1)'
FunctionEnd

; In: $R3 = window, $R1 $R2 = screen point. Out: $R4 = 1 when inside.
Function ${un}mdHit
  StrCpy $R4 0
  ${If} $R3 == 0
    Return
  ${EndIf}
  System::Call '*(i, i, i, i) p .R5'
  System::Call 'user32::GetWindowRect(p R3, p R5)'
  System::Call '*$R5(i .R6, i .R7, i .R8, i .R9)'
  System::Free $R5
  ${If} $R1 >= $R6
  ${AndIf} $R1 < $R8
  ${AndIf} $R2 >= $R7
  ${AndIf} $R2 < $R9
    StrCpy $R4 1
  ${EndIf}
FunctionEnd

Function ${un}mdHoverTick
  System::Call '*(i, i) p .R5'
  System::Call 'user32::GetCursorPos(p R5)'
  System::Call '*$R5(i .R1, i .R2)'
  System::Free $R5
  StrCpy $R0 0
  StrCpy $R3 $mdBtnPri
  Call ${un}mdHit
  ${IfThen} $R4 = 1 ${|} StrCpy $R0 $R3 ${|}
  StrCpy $R3 $mdBtnSec
  Call ${un}mdHit
  ${IfThen} $R4 = 1 ${|} StrCpy $R0 $R3 ${|}
  StrCpy $R3 $mdBtnAlt
  Call ${un}mdHit
  ${IfThen} $R4 = 1 ${|} StrCpy $R0 $R3 ${|}
  ${If} $R0 != $mdHover
    StrCpy $R3 $mdHover
    StrCpy $mdHover $R0
    Call ${un}mdPaintButton
    StrCpy $R3 $mdHover
    Call ${un}mdPaintButton
  ${EndIf}
FunctionEnd

; In: $R0 = check box number.
Function ${un}mdPaintToggle
  ${If} $R0 = 1
    StrCpy $R1 $mdOpt1
    StrCpy $R2 $mdTgO1
    StrCpy $R3 $mdTgI1
  ${ElseIf} $R0 = 2
    StrCpy $R1 $mdOpt2
    StrCpy $R2 $mdTgO2
    StrCpy $R3 $mdTgI2
  ${ElseIf} $R0 = 3
    StrCpy $R1 $mdOpt3
    StrCpy $R2 $mdTgO3
    StrCpy $R3 $mdTgI3
  ${ElseIf} $R0 = 4
    StrCpy $R1 $mdOpt4
    StrCpy $R2 $mdTgO4
    StrCpy $R3 $mdTgI4
  ${Else}
    StrCpy $R1 $mdOpt5
    StrCpy $R2 $mdTgO5
    StrCpy $R3 $mdTgI5
  ${EndIf}
  ${If} $R1 = 1
    !insertmacro MD_COLORS $R2 ACC ACC
    !insertmacro MD_COLORS $R3 ONACC ACC
    SendMessage $R3 ${WM_SETTEXT} 0 "STR:${MD_CHECK}"
  ${Else}
    !insertmacro MD_COLORS $R2 BOX BOX
    !insertmacro MD_COLORS $R3 BG BG
    SendMessage $R3 ${WM_SETTEXT} 0 "STR:"
  ${EndIf}
  System::Call 'user32::InvalidateRect(p R2, p 0, i 1)'
  System::Call 'user32::InvalidateRect(p R3, p 0, i 1)'
FunctionEnd

Function ${un}mdToggleClick
  Pop $0
  nsDialogs::GetUserData $0
  Pop $R0
  ${If} $R0 = 1
    IntOp $mdOpt1 1 - $mdOpt1
  ${ElseIf} $R0 = 2
    IntOp $mdOpt2 1 - $mdOpt2
  ${ElseIf} $R0 = 3
    IntOp $mdOpt3 1 - $mdOpt3
  ${ElseIf} $R0 = 4
    IntOp $mdOpt4 1 - $mdOpt4
  ${ElseIf} $R0 = 5
    IntOp $mdOpt5 1 - $mdOpt5
  ${EndIf}
  Call ${un}mdPaintToggle
FunctionEnd

; Progress page: icon, a title, the current step and a thin accent bar.
Function ${un}mdInstShow
  Call ${un}mdHideOuter
  FindWindow $mdDlg "#32770" "" $HWNDPARENT
  !insertmacro MD_COLORS $mdDlg TEXT BG
  GetDlgItem $0 $mdDlg 1016 ; details list
  ShowWindow $0 ${SW_HIDE}
  GetDlgItem $0 $mdDlg 1027 ; "Show details"
  ShowWindow $0 ${SW_HIDE}

  IntOp $2 $mdW - $mdIconPx
  IntOp $2 $2 / 2
  !insertmacro MD_SCALE $3 84
  System::Call 'user32::CreateWindowExW(i 0, w "STATIC", w "", i 0x50000003, i r2, i r3, i $mdIconPx, i $mdIconPx, p $mdDlg, p 0, p 0, p 0) p .r0'
  SendMessage $0 0x170 $mdHIcon 0
  !insertmacro MD_COLORS $0 TEXT BG

  !if "${un}" == "un."
    StrCpy $1 "Removing md"
  !else
    StrCpy $1 "Installing md"
  !endif
  !insertmacro MD_SCALE $3 172
  !insertmacro MD_SCALE $4 40
  System::Call 'user32::CreateWindowExW(i 0, w "STATIC", w r1, i 0x50000281, i 0, i r3, i $mdW, i r4, p $mdDlg, p 0, p 0, p 0) p .r0'
  SendMessage $0 ${WM_SETFONT} $mdFontHead 1
  !insertmacro MD_COLORS $0 TEXT BG

  GetDlgItem $0 $mdDlg 1006 ; current step
  System::Call 'user32::GetWindowLongW(p r0, i -16) i .r1'
  IntOp $1 $1 | 0x4081 ; SS_CENTER | SS_NOPREFIX | SS_ENDELLIPSIS
  System::Call 'user32::SetWindowLongW(p r0, i -16, i r1)'
  !insertmacro MD_SCALE $2 48
  !insertmacro MD_SCALE $3 220
  !insertmacro MD_SCALE $4 504
  !insertmacro MD_SCALE $5 24
  System::Call 'user32::SetWindowPos(p r0, p 0, i r2, i r3, i r4, i r5, i 0x14)'
  SendMessage $0 ${WM_SETFONT} $mdFontBody 1
  !insertmacro MD_COLORS $0 MUTED BG

  GetDlgItem $0 $mdDlg 1004 ; progress bar: unthemed, so it takes our colours
  System::Call 'uxtheme::SetWindowTheme(p r0, w "", w "")'
  System::Call 'user32::GetWindowLongW(p r0, i -16) i .r1'
  IntOp $1 $1 & 0xFF7FFFFF ; no WS_BORDER
  System::Call 'user32::SetWindowLongW(p r0, i -16, i r1)'
  System::Call 'user32::SetWindowLongW(p r0, i -20, i 0)'
  ${If} $mdLight = 1
    SendMessage $0 0x409 0 ${L_ACC_REF}  ; PBM_SETBARCOLOR
    SendMessage $0 0x2001 0 ${L_RULE_REF} ; PBM_SETBKCOLOR
  ${Else}
    SendMessage $0 0x409 0 ${D_ACC_REF}
    SendMessage $0 0x2001 0 ${D_RULE_REF}
  ${EndIf}
  !insertmacro MD_SCALE $2 96
  !insertmacro MD_SCALE $3 262
  !insertmacro MD_SCALE $4 408
  !insertmacro MD_SCALE $5 4
  System::Call 'user32::SetWindowPos(p r0, p 0, i r2, i r3, i r4, i r5, i 0x34)'
FunctionEnd

!undef MD_UN
!macroend
