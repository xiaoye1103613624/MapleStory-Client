int __thiscall sub_8F2C31(_DWORD *this, int a2, IWzCanvas *a3)
{
  int result; // eax
  int v5; // ebx
  bool v6; // zf
  int v7; // eax
  int v8; // ecx
  int v9; // eax
  int v10; // eax
  void *FontByType; // eax
  int *v12; // ecx
  _DWORD *Instance; // eax
  int v14; // esi
  _DWORD *v15; // eax
  int v16; // eax
  int v17; // eax
  VARIANTARG **v18; // eax
  int v19; // edx
  int v20; // edi
  int v21; // eax
  IWzCanvas *v22; // edi
  int v23; // esi
  int v24; // ecx
  int v25; // eax
  int v26; // eax
  void *v27; // eax
  int v28; // eax
  int *v29; // ecx
  _DWORD *v30; // eax
  int v31; // eax
  int v32; // eax
  _DWORD *v33; // eax
  char **String; // eax
  void *v35; // eax
  int v36; // eax
  int *v37; // ecx
  _DWORD *v38; // eax
  int v39; // eax
  int v40; // eax
  int v41; // [esp-14h] [ebp-C4h]
  int v42; // [esp-14h] [ebp-C4h]
  int v43; // [esp-14h] [ebp-C4h]
  int *v44; // [esp-10h] [ebp-C0h] BYREF
  int v45; // [esp-Ch] [ebp-BCh]
  char *v46; // [esp-8h] [ebp-B8h]
  VARIANTARG *p_pvargDest; // [esp-4h] [ebp-B4h]
  VARIANTARG v48; // [esp+Ch] [ebp-A4h] BYREF
  VARIANTARG v49; // [esp+1Ch] [ebp-94h] BYREF
  VARIANTARG v50; // [esp+2Ch] [ebp-84h] BYREF
  VARIANTARG pvarg; // [esp+3Ch] [ebp-74h] BYREF
  VARIANTARG pvargDest; // [esp+4Ch] [ebp-64h] BYREF
  char v53[4]; // [esp+5Ch] [ebp-54h] BYREF
  int v54; // [esp+60h] [ebp-50h]
  IWzCanvas *v55; // [esp+64h] [ebp-4Ch]
  int v56; // [esp+68h] [ebp-48h] BYREF
  VARIANTARG v57; // [esp+6Ch] [ebp-44h] BYREF
  int **v58; // [esp+7Ch] [ebp-34h]
  int **v59; // [esp+80h] [ebp-30h] BYREF
  int **Skill; // [esp+84h] [ebp-2Ch]
  IWzCanvas *v61; // [esp+88h] [ebp-28h]
  _DWORD *v62; // [esp+8Ch] [ebp-24h]
  int v63; // [esp+90h] [ebp-20h] BYREF
  int v64; // [esp+94h] [ebp-1Ch]
  int v65; // [esp+98h] [ebp-18h]
  int v66; // [esp+9Ch] [ebp-14h]
  int v67; // [esp+A0h] [ebp-10h] BYREF
  int v68; // [esp+ACh] [ebp-4h]

  result = a2; /*0x8f2c41*/
  v62 = this; /*0x8f2c4d*/
  if ( a2 != 0 )
  {
    v5 = *(this + 2) - 34 * a2 - 20; /*0x8f2c60*/
    v66 = v5; /*0x8f2c67*/
    sub_402FAB(a1: 0, a2: 3); /*0x8f2c6a*/
    v6 = *(this + 4) == 0; /*0x8f2c6f*/
    v68 = 0; /*0x8f2c72*/
    if ( v6 ) /*0x8f2c75*/
      _com_issue_error(a1: -2147467261); /*0x8f2c7c*/
    IWzGr2DLayer::GetCanvas(a1: &a2, a2: &pvarg); /*0x8f2c8c*/
    LOBYTE(v68) = 2; /*0x8f2c95*/
    v7 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f2c99*/
    if ( v7 < 0 ) /*0x8f2ca1*/
      _com_issue_error(a1: v7); /*0x8f2ca4*/
    sub_402FAB(a1: 255, a2: 3); /*0x8f2cb3*/
    v67 = *(this + 312); /*0x8f2cbe*/
    LOBYTE(v68) = 3; /*0x8f2cc6*/
    if ( a2 == 0 ) /*0x8f2cca*/
      _com_issue_error(a1: -2147467261); /*0x8f2cd1*/
    v8 = *a2; /*0x8f2cd9*/
    v64 = a2; /*0x8f2cee*/
    v9 = (*(v8 + 128))( /*0x8f2cf2*/
           a1: a2,
           a2: 10,
           a3: v5 + 1,
           a4: v67,
           a5: *&v57.vt,
           a6: v57.decVal.Hi32,
           a7: v57.lVal,
           a8: v57.cyVal.Hi);
    if ( v9 < 0 ) /*0x8f2cfa*/
      _com_issue_errorex(a1: v9, a2: v64, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f2d05*/
    LOBYTE(v68) = 2; /*0x8f2d0e*/
    v10 = ZComAPI::ZComVariantCopy(pvarg: &v57); /*0x8f2d12*/
    if ( v10 < 0 ) /*0x8f2d1a*/
      _com_issue_error(a1: v10); /*0x8f2d1d*/
    sub_402F85(&pvargDest, pvargSrc: &pvargSrc); /*0x8f2d2b*/
    LOBYTE(v68) = 4; /*0x8f2d34*/
    sub_402F85(pvargDest: &v57, pvargSrc: &pvargSrc); /*0x8f2d38*/
    p_pvargDest = &pvargDest; /*0x8f2d43*/
    v46 = &v57; /*0x8f2d47*/
    LOBYTE(v68) = 5; /*0x8f2d4e*/
    FontByType = CUIToolTip::GetFontByType(a1: &v67, a2: 17); /*0x8f2d52*/
    LOBYTE(v68) = 6; /*0x8f2d59*/
    v45 = sub_4284A5(this: FontByType); /*0x8f2d62*/
    v44 = v12; /*0x8f2d63*/
    v59 = &v44; /*0x8f2d66*/
    Instance = StringPool::GetInstance(); /*0x8f2d6f*/
    StringPool::GetBSTR(this: Instance, a2: &v44, a3: SP_2007__REQUIRED_); /*0x8f2d76*/
    v14 = v66; /*0x8f2d7b*/
    v41 = v66 - 3; /*0x8f2d81*/
    LOBYTE(v68) = 6; /*0x8f2d87*/
    v15 = sub_414576(a1: &a2); /*0x8f2d8b*/
    IWzCanvas::DrawTextA(this: v15, nLeft: 16, nTop: v41, sText: v44, pFont: v45, vAlpha: v46, vTabOrg: p_pvargDest); /*0x8f2d92*/
    sub_45BAEE(a1: &v67); /*0x8f2d9a*/
    LOBYTE(v68) = 4; /*0x8f2da3*/
    v16 = ZComAPI::ZComVariantCopy(pvarg: &v57); /*0x8f2da7*/
    if ( v16 < 0 ) /*0x8f2daf*/
      _com_issue_error(a1: v16); /*0x8f2db2*/
    LOBYTE(v68) = 2; /*0x8f2dbb*/
    v17 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f2dbf*/
    if ( v17 < 0 ) /*0x8f2dc7*/
      _com_issue_error(a1: v17); /*0x8f2dca*/
    v63 = 0; /*0x8f2dcf*/
    v66 = v14 + 15; /*0x8f2dd6*/
    v18 = *(a3 + 20); /*0x8f2ddc*/
    LOBYTE(v68) = 8; /*0x8f2de1*/
    if ( v18 != 0 )
    {
      v65 = v14 + 17; /*0x8f2dee*/
      while ( 1 )
      {
        p_pvargDest = *v18; /*0x8f2df8*/
        v19 = *(v18 != 0 ? v18 - 3 : 4);
        v58 = v18; /*0x8f2e11*/
        v67 = v19 != 0 ? v19 + 16 : 0;
        Skill = CSkillInfo::GetSkill(a1: p_pvargDest); /*0x8f2e24*/
        a3 = Skill[43]; /*0x8f2e30*/
        sub_4156B8(this: &a3); /*0x8f2e33*/
        LOBYTE(v68) = 9; /*0x8f2e3c*/
        if ( a2 == 0 ) /*0x8f2e45*/
          _com_issue_error(a1: -2147467261); /*0x8f2e48*/
        v20 = a2; /*0x8f2e50*/
        v21 = (*(*a2 + 140))(a1: a2, a2: 10, a3: v65 - 3, a4: 34, a5: 34, a6: -1593835521); /*0x8f2e65*/
        if ( v21 < 0 ) /*0x8f2e6d*/
          _com_issue_errorex(a1: v21, a2: v20, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f2e76*/
        sub_402F85(&pvargDest, pvargSrc: &pvargSrc); /*0x8f2e7f*/
        LOBYTE(v68) = 10; /*0x8f2e88*/
        if ( a3 == 0 ) /*0x8f2e8c*/
          _com_issue_error(a1: -2147467261); /*0x8f2e8f*/
        v61 = a3; /*0x8f2ea5*/
        v55 = a3; /*0x8f2ea8*/
        v22 = a3; /*0x8f2eb7*/
        if ( a2 == 0 ) /*0x8f2eba*/
          _com_issue_error(a1: -2147467261); /*0x8f2ebd*/
        v23 = a2; /*0x8f2ec2*/
        v64 = a2; /*0x8f2ec8*/
        v54 = sub_40B947(a1: a3); /*0x8f2ed3*/
        v61 = sub_40B920(a1: v61); /*0x8f2edd*/
        v24 = 11 - IWzCanvas::Getcx(this: v22); /*0x8f2eed*/
        v25 = (*(*v23 + 132))( /*0x8f2f13*/
                a1: v64,
                a2: v24,
                a3: v66,
                a4: v55,
                a5: 255,
                a6: v61,
                a7: v54,
                a8: 0,
                a9: 0,
                a10: 0,
                a11: 0,
                a12: *&pvargDest.vt,
                a13: pvargDest.decVal.Hi32,
                a14: pvargDest.lVal,
                a15: pvargDest.cyVal.Hi);
        if ( v25 < 0 ) /*0x8f2f1b*/
          _com_issue_errorex(a1: v25, a2: v64, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f2f26*/
        LOBYTE(v68) = 9; /*0x8f2f2f*/
        v26 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f2f33*/
        if ( v26 < 0 ) /*0x8f2f3b*/
          _com_issue_error(a1: v26); /*0x8f2f3e*/
        sub_402F85(pvargDest: &v49, pvargSrc: &pvargSrc); /*0x8f2f4a*/
        LOBYTE(v68) = 11; /*0x8f2f53*/
        sub_402F85(pvargDest: &v57, pvargSrc: &pvargSrc); /*0x8f2f57*/
        p_pvargDest = &v49; /*0x8f2f65*/
        v46 = &v57; /*0x8f2f69*/
        LOBYTE(v68) = 12; /*0x8f2f70*/
        v27 = CUIToolTip::GetFontByType(a1: v53, a2: 18); /*0x8f2f74*/
        LOBYTE(v68) = 13; /*0x8f2f7b*/
        v45 = sub_4284A5(this: v27); /*0x8f2f84*/
        v28 = sub_428226(a1: Skill + 1); /*0x8f2f8b*/
        v44 = v29; /*0x8f2f90*/
        Skill = &v44; /*0x8f2f93*/
        _bstr_t::_bstr_t(a1: v28); /*0x8f2f97*/
        v42 = v65; /*0x8f2f9c*/
        LOBYTE(v68) = 13; /*0x8f2fa4*/
        v30 = sub_414576(a1: &a2); /*0x8f2fa8*/
        IWzCanvas::DrawTextA(this: v30, nLeft: 50, nTop: v42, sText: v44, pFont: v45, vAlpha: v46, vTabOrg: p_pvargDest); /*0x8f2faf*/
        sub_45BAEE(a1: v53); /*0x8f2fb7*/
        LOBYTE(v68) = 11; /*0x8f2fc0*/
        v31 = ZComAPI::ZComVariantCopy(pvarg: &v57); /*0x8f2fc4*/
        if ( v31 < 0 ) /*0x8f2fcc*/
          _com_issue_error(a1: v31); /*0x8f2fcf*/
        LOBYTE(v68) = 9; /*0x8f2fdb*/
        v32 = ZComAPI::ZComVariantCopy(pvarg: &v49); /*0x8f2fdf*/
        if ( v32 < 0 ) /*0x8f2fe7*/
          _com_issue_error(a1: v32); /*0x8f2fea*/
        p_pvargDest = SP_2006_LEVEL__D; /*0x8f2ff2*/
        v46 = &v56; /*0x8f2ff7*/
        v33 = StringPool::GetInstance(); /*0x8f2ff8*/
        String = StringPool::GetString(this: v33, result: v46, nIdx: p_pvargDest); /*0x8f2fff*/
        p_pvargDest = v58[1]; /*0x8f3007*/
        v46 = *String; /*0x8f300c*/
        LOBYTE(v68) = 15; /*0x8f3011*/
        ZXString<char>::Format(a1: &v63, a2: v46, a3: p_pvargDest); /*0x8f3015*/
        LOBYTE(v68) = 9; /*0x8f3022*/
        if ( v56 != 0 ) /*0x8f3026*/
          ZXString<char>::_Release(lpAddend: (v56 - 12)); /*0x8f302c*/
        sub_402F85(pvargDest: &v48, pvargSrc: &pvargSrc); /*0x8f3039*/
        LOBYTE(v68) = 16; /*0x8f3045*/
        sub_402F85(pvargDest: &v50, pvargSrc: &pvargSrc); /*0x8f3049*/
        p_pvargDest = &v48; /*0x8f3057*/
        v46 = &v50; /*0x8f305e*/
        LOBYTE(v68) = 17; /*0x8f3065*/
        v35 = CUIToolTip::GetFontByType(a1: &v59, a2: 18); /*0x8f3069*/
        LOBYTE(v68) = 18; /*0x8f3070*/
        v45 = sub_4284A5(this: v35); /*0x8f3079*/
        v36 = sub_428226(a1: &v63); /*0x8f307d*/
        v44 = v37; /*0x8f3082*/
        v58 = &v44; /*0x8f3085*/
        _bstr_t::_bstr_t(a1: v36); /*0x8f3089*/
        v43 = v65 + 12; /*0x8f3094*/
        LOBYTE(v68) = 18; /*0x8f309a*/
        v38 = sub_414576(a1: &a2); /*0x8f309e*/
        IWzCanvas::DrawTextA(this: v38, nLeft: 50, nTop: v43, sText: v44, pFont: v45, vAlpha: v46, vTabOrg: p_pvargDest); /*0x8f30a5*/
        LOBYTE(v68) = 17; /*0x8f30af*/
        if ( v59 != 0 ) /*0x8f30b3*/
          ((*v59)[2])(a1: v59); /*0x8f30b8*/
        LOBYTE(v68) = 16; /*0x8f30c2*/
        v39 = ZComAPI::ZComVariantCopy(pvarg: &v50); /*0x8f30c6*/
        if ( v39 < 0 ) /*0x8f30ce*/
          _com_issue_error(a1: v39); /*0x8f30d1*/
        LOBYTE(v68) = 9; /*0x8f30dd*/
        v40 = ZComAPI::ZComVariantCopy(pvarg: &v48); /*0x8f30e1*/
        if ( v40 < 0 ) /*0x8f30e9*/
          _com_issue_error(a1: v40); /*0x8f30ec*/
        v66 += 34; /*0x8f30f4*/
        v65 += 34; /*0x8f30f8*/
        LOBYTE(v68) = 8; /*0x8f30fe*/
        if ( a3 != 0 ) /*0x8f3102*/
          (*(*a3 + 8))(a1: a3); /*0x8f3107*/
        if ( v67 == 0 ) /*0x8f310d*/
          break; /*0x8f310d*/
        v18 = v67; /*0x8f2df3*/
      }
    }
    LOBYTE(v68) = 2; /*0x8f3116*/
    ZXString<char>::_Release(a1: &v63); /*0x8f311a*/
    result = a2; /*0x8f311f*/
    v68 = -1; /*0x8f3122*/
    if ( a2 != 0 ) /*0x8f3128*/
      return (*(*a2 + 8))(a1: a2); /*0x8f312d*/
  }
  return result; /*0x8f3130*/
}