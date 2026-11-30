#ifndef PALM_FORM_H
#define PALM_FORM_H

#include "palm/types.h"

#ifdef __cplusplus
extern "C" {
#endif

#define frmDIAPolicyStayOpen 0
#define frmDIAPolicyCustom 1
#define grimpalmMessageAlert 1003

FormType *FrmNewForm(UInt16 formID, const Char *titleStrP, Coord x, Coord y, Coord width, Coord height,
                     Boolean modal, UInt16 defaultButton, UInt16 helpRscID, UInt16 menuRscID);
void FrmDeleteForm(FormType *formP);
void FrmSetActiveForm(FormType *formP);
FormType *FrmGetActiveForm(void);
WinHandle FrmGetWindowHandle(const FormType *formP);
void FrmCloseAllForms(void);
void FrmDrawForm(FormType *formP);
UInt16 FrmAlert(UInt16 alertID);
UInt16 FrmCustomAlert(UInt16 alertID, const Char *s1, const Char *s2, const Char *s3);
Err FrmSetDIAPolicyAttr(FormType *formP, UInt16 diaPolicy);

#ifdef __cplusplus
}
#endif

#endif
