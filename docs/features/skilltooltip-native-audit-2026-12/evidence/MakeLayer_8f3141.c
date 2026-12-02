int __thiscall CUIToolTip::MakeLayer(int *this, int a2, int *a3, int *a4, int a5, _DWORD *a6, int *a7, int a8)
{
  int *v8; // eax
  int *v9; // edx
  bool v10; // zf
  int **v12; // eax
  int *v13; // edi
  int v14; // eax
  int v15; // eax
  int v16; // ecx
  int v17; // eax
  int v18; // eax
  int v19; // eax
  int v20; // ecx
  int v21; // ecx
  int **v22; // eax
  int *v23; // esi
  int v24; // eax
  int v25; // eax
  int v26; // eax
  int v27; // ecx
  int v28; // eax
  int v29; // eax
  int v30; // eax
  int *v31; // esi
  int v32; // eax
  int v33; // ecx
  int v34; // eax
  int v35; // eax
  int v36; // edx
  int v37; // eax
  int v38; // eax
  int v39; // edx
  int v40; // eax
  int v41; // eax
  int v42; // ecx
  int v43; // eax
  int v44; // eax
  int v45; // edx
  int v46; // eax
  int v47; // eax
  int v48; // ecx
  int v49; // eax
  void *v50; // eax
  IWzGr2DLayer *v51; // eax
  int v53; // [esp-10h] [ebp-5Ch]
  int v54; // [esp-Ch] [ebp-58h]
  VARIANTARG v55; // [esp+Ch] [ebp-40h] BYREF
  VARIANTARG pvargDest; // [esp+1Ch] [ebp-30h] BYREF
  VARIANTARG pvarg; // [esp+2Ch] [ebp-20h] BYREF
  int *v58; // [esp+3Ch] [ebp-10h] BYREF
  int v59; // [esp+48h] [ebp-4h]

  v8 = a3; /*0x8f314e*/
  v9 = a4; /*0x8f3151*/
  v10 = a7 == 0; /*0x8f3159*/
  v58 = 0; /*0x8f315e*/
  *(this + 5) = a3; /*0x8f3161*/
  *(this + 6) = v9; /*0x8f3164*/
  if ( v10 )
  {
    if ( v8 < 0 ) /*0x8f32b6*/
    {
      a3 = 0; /*0x8f32b8*/
      v8 = 0; /*0x8f32bb*/
    }
    if ( v9 < 0 ) /*0x8f32bf*/
    {
      a4 = 0; /*0x8f32c1*/
      v9 = 0; /*0x8f32c4*/
    }
    v20 = *(this + 3); /*0x8f32c6*/
    if ( v8 + v20 > 799 ) /*0x8f32d3*/
      a3 = (799 - v20); /*0x8f32d7*/
    v21 = *(this + 2); /*0x8f32da*/
    if ( v9 + v21 > 599 ) /*0x8f32e6*/
      a4 = (599 - v21); /*0x8f32ea*/
    sub_402F85(pvargDest: &pvarg, pvargSrc: &pvargSrc); /*0x8f32f6*/
    v59 = 4; /*0x8f32ff*/
    sub_402F85(&pvargDest, pvargSrc: &pvargSrc); /*0x8f3306*/
    LOBYTE(v59) = 5; /*0x8f3321*/
    if ( dword_BF14EC == 0 ) /*0x8f3325*/
      _com_issue_error(a1: -2147467261); /*0x8f332c*/
    v22 = IWzGr2D::CreateLayer(
            this: dword_BF14EC,
            a2: &v58,
            nLeft: a3,
            nTop: a4,
            uWidth: *(this + 3),
            uHeight: *(this + 2),
            z: a6 != 0 ? 210 : 10,
            vCanvas: &pvargDest,
            dwFilter: &pvarg);
    v23 = this + 4; /*0x8f3357*/
    sub_428712(a1: *v22); /*0x8f335c*/
    sub_4156C5(a1: &v58); /*0x8f3364*/
    LOBYTE(v59) = 4; /*0x8f336d*/
    v24 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f3371*/
    if ( v24 < 0 ) /*0x8f3379*/
      _com_issue_error(a1: v24); /*0x8f337c*/
    v59 = -1; /*0x8f3381*/
    v25 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f3389*/
    if ( v25 < 0 ) /*0x8f3391*/
      _com_issue_error(a1: v25); /*0x8f3394*/
    v26 = *CWndMan::GetOrgWindow(this: TSingleton<CWndMan>::ms_pInstance, a2: &a3); /*0x8f33a8*/
    v59 = 6; /*0x8f33b0*/
    sub_410FDF(this: &pvargDest, a2: v26, a3: 1); /*0x8f33b7*/
    v10 = *v23 == 0; /*0x8f33bc*/
    LOBYTE(v59) = 7; /*0x8f33be*/
    if ( v10 ) /*0x8f33c2*/
      _com_issue_error(a1: -2147467261); /*0x8f33c9*/
    v27 = **v23; /*0x8f33d0*/
    a4 = *v23; /*0x8f33de*/
    v28 = (*(v27 + 100))( /*0x8f33e2*/
            a1: a4,
            a2: *&pvargDest.vt,
            a3: pvargDest.decVal.Hi32,
            a4: pvargDest.lVal,
            a5: pvargDest.cyVal.Hi);
    if ( v28 < 0 ) /*0x8f33e7*/
      _com_issue_errorex(a1: v28, a2: a4, a3: dword_BD8348); /*0x8f33f2*/
    LOBYTE(v59) = 6; /*0x8f33fb*/
    v29 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f33ff*/
    if ( v29 < 0 ) /*0x8f3407*/
      _com_issue_error(a1: v29); /*0x8f340a*/
    v59 = -1; /*0x8f340f*/
    sub_41569E(a1: &a3); /*0x8f3416*/
  }
  else
  {
    sub_402F85(&pvargDest, pvargSrc: &pvargSrc); /*0x8f3176*/
    v59 = 0; /*0x8f317f*/
    sub_402F85(pvargDest: &pvarg, pvargSrc: &pvargSrc); /*0x8f3182*/
    LOBYTE(v59) = 1; /*0x8f319b*/
    if ( dword_BF14EC == 0 ) /*0x8f319f*/
      _com_issue_error(a1: -2147467261); /*0x8f31a6*/
    v12 = IWzGr2D::CreateLayer(
            this: dword_BF14EC,
            a2: &v58,
            nLeft: 0,
            nTop: 0,
            uWidth: *(this + 3),
            uHeight: *(this + 2),
            z: a6 != 0 ? 0xD2 : 0,
            vCanvas: &pvarg,
            dwFilter: &pvargDest);
    v13 = this + 4; /*0x8f31cf*/
    sub_428712(a1: *v12); /*0x8f31d4*/
    sub_4156C5(a1: &v58); /*0x8f31dc*/
    LOBYTE(v59) = 0; /*0x8f31e1*/
    v14 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f31e9*/
    if ( v14 < 0 ) /*0x8f31f1*/
      _com_issue_error(a1: v14); /*0x8f31f4*/
    v59 = -1; /*0x8f31f9*/
    v15 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f3201*/
    if ( v15 < 0 ) /*0x8f3209*/
      _com_issue_error(a1: v15); /*0x8f320c*/
    sub_402F85(pvargDest: &pvarg, pvargSrc: &pvargSrc); /*0x8f3215*/
    v59 = 2; /*0x8f321e*/
    sub_402F85(&pvargDest, pvargSrc: &pvargSrc); /*0x8f3225*/
    v10 = *v13 == 0; /*0x8f322a*/
    LOBYTE(v59) = 3; /*0x8f322d*/
    if ( v10 ) /*0x8f3231*/
      _com_issue_error(a1: -2147467261); /*0x8f3238*/
    v16 = **v13; /*0x8f3249*/
    a6 = *v13; /*0x8f325f*/
    v17 = (*(v16 + 144))( /*0x8f3263*/
            a1: a6,
            a2: a3,
            a3: a4,
            a4: *&pvargDest.vt,
            a5: pvargDest.decVal.Hi32,
            a6: pvargDest.lVal,
            a7: pvargDest.cyVal.Hi,
            a8: *&pvarg.vt,
            a9: pvarg.decVal.Hi32,
            a10: pvarg.lVal,
            a11: pvarg.cyVal.Hi);
    if ( v17 < 0 ) /*0x8f326b*/
      _com_issue_errorex(a1: v17, a2: a6, a3: dword_BD8348); /*0x8f3276*/
    LOBYTE(v59) = 2; /*0x8f327f*/
    v18 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f3283*/
    if ( v18 < 0 ) /*0x8f328b*/
      _com_issue_error(a1: v18); /*0x8f328e*/
    v59 = -1; /*0x8f3293*/
    v19 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f329b*/
    if ( v19 < 0 ) /*0x8f32a3*/
      _com_issue_error(a1: v19); /*0x8f32aa*/
  }
  sub_402FAB(a1: 0, a2: 3); /*0x8f3422*/
  v10 = *(this + 4) == 0; /*0x8f3427*/
  v59 = 8; /*0x8f342e*/
  a3 = this + 4; /*0x8f3435*/
  if ( v10 ) /*0x8f343d*/
    _com_issue_error(a1: -2147467261); /*0x8f3440*/
  IWzGr2DLayer::GetCanvas(a1: &a7, a2: &v55); /*0x8f344f*/
  LOBYTE(v59) = 10; /*0x8f3458*/
  v30 = ZComAPI::ZComVariantCopy(pvarg: &v55); /*0x8f345c*/
  if ( v30 < 0 ) /*0x8f3464*/
    _com_issue_error(a1: v30); /*0x8f3467*/
  if ( a7 == 0 ) /*0x8f3470*/
    _com_issue_error(a1: -2147467261); /*0x8f3473*/
  v31 = a7; /*0x8f3481*/
  v32 = (*(*a7 + 140))(a1: a7, a2: 0, a3: 0, a4: *(this + 3), a5: *(this + 2), a6: a8); /*0x8f348d*/
  if ( v32 < 0 ) /*0x8f3495*/
    _com_issue_errorex(a1: v32, a2: v31, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f349e*/
  if ( a7 == 0 ) /*0x8f34a8*/
    _com_issue_error(a1: -2147467261); /*0x8f34ab*/
  v33 = *a7; /*0x8f34b3*/
  a4 = a7; /*0x8f34c5*/
  v34 = (*(v33 + 140))(a1: a7, a2: 0, a3: 0, a4: 1, a5: 1, a6: 0xFFFFFF); /*0x8f34c8*/
  if ( v34 < 0 ) /*0x8f34d0*/
    _com_issue_errorex(a1: v34, a2: a4, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f34db*/
  if ( a7 == 0 ) /*0x8f34e5*/
    _com_issue_error(a1: -2147467261); /*0x8f34ec*/
  v35 = *(this + 3); /*0x8f34f4*/
  v36 = *a7; /*0x8f34f7*/
  a4 = a7; /*0x8f3501*/
  v37 = (*(v36 + 140))(a1: a7, a2: v35 - 1, a3: 0, a4: 1, a5: 1, a6: 0xFFFFFF); /*0x8f3504*/
  if ( v37 < 0 ) /*0x8f350c*/
    _com_issue_errorex(a1: v37, a2: a4, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f3517*/
  if ( a7 == 0 ) /*0x8f3521*/
    _com_issue_error(a1: -2147467261); /*0x8f3528*/
  v38 = *(this + 2); /*0x8f3530*/
  v39 = *a7; /*0x8f3533*/
  a4 = a7; /*0x8f353d*/
  v40 = (*(v39 + 140))(a1: a7, a2: 0, a3: v38 - 1, a4: 1, a5: 1, a6: 0xFFFFFF); /*0x8f3540*/
  if ( v40 < 0 ) /*0x8f3548*/
    _com_issue_errorex(a1: v40, a2: a4, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f3553*/
  if ( a7 == 0 ) /*0x8f355c*/
    _com_issue_error(a1: -2147467261); /*0x8f3563*/
  v41 = *(this + 2); /*0x8f3568*/
  v42 = *(this + 3); /*0x8f356b*/
  a4 = a7; /*0x8f357b*/
  v43 = (*(*a7 + 140))(a1: a7, a2: v42 - 1, a3: v41 - 1, a4: 1, a5: 1, a6: 0xFFFFFF); /*0x8f3580*/
  if ( v43 < 0 ) /*0x8f3588*/
    _com_issue_errorex(a1: v43, a2: a4, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f3593*/
  if ( a5 != 0 ) /*0x8f359c*/
  {
    if ( a7 == 0 ) /*0x8f35a7*/
      _com_issue_error(a1: -2147467261); /*0x8f35ae*/
    v44 = *(this + 2); /*0x8f35b6*/
    v45 = *a7; /*0x8f35b9*/
    a4 = a7; /*0x8f35c5*/
    v46 = (*(v45 + 140))(a1: a7, a2: 1, a3: 2, a4: 1, a5: v44 - 4, a6: 0xFFFFFF); /*0x8f35c8*/
    if ( v46 < 0 ) /*0x8f35d0*/
      _com_issue_errorex(a1: v46, a2: a4, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f35db*/
    if ( a7 == 0 ) /*0x8f35e4*/
      _com_issue_error(a1: -2147467261); /*0x8f35eb*/
    v47 = *(this + 2); /*0x8f35f0*/
    v48 = *(this + 3); /*0x8f35f3*/
    a4 = a7; /*0x8f3607*/
    v49 = (*(*a7 + 140))(a1: a7, a2: v48 - 2, a3: 2, a4: 1, a5: v47 - 4, a6: 0xFFFFFF); /*0x8f360c*/
    if ( v49 < 0 ) /*0x8f3614*/
      _com_issue_errorex(a1: v49, a2: a4, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f361f*/
    if ( a7 == 0 ) /*0x8f3628*/
      _com_issue_error(a1: -2147467261); /*0x8f362f*/
    sub_55BDA5(this: a7, a2: 2, a3: 1, a4: *(this + 3) - 4, a5: 1, a6: 0xFFFFFF); /*0x8f3643*/
    v54 = *(this + 3) - 4; /*0x8f3650*/
    v53 = *(this + 2) - 2; /*0x8f3656*/
    v50 = sub_414576(a1: &a7); /*0x8f365c*/
    sub_55BDA5(this: v50, a2: 2, a3: v53, a4: v54, a5: 1, a6: 0xFFFFFF); /*0x8f3663*/
  }
  v51 = sub_4281FB(a1: a3); /*0x8f366d*/
  IWzGr2DLayer::Putcolor(this: v51, a2: 0xFFFFFFFF); /*0x8f3674*/
  sub_4281DD(a1: &a7); /*0x8f3680*/
  sub_4156AB(a1: &a7); /*0x8f3688*/
  return a2; /*0x8f368d*/
}