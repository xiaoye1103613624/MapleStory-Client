int __thiscall sub_8F3BC3(_DWORD *this, int a2)
{
  _DWORD *v2; // edi
  int result; // eax
  bool v4; // zf
  int v5; // eax
  VARIANTARG *v6; // esi
  int v7; // eax
  bool v8; // cc
  _DWORD *v9; // ebx
  int v10; // esi
  void *FontByType; // eax
  int v12; // eax
  int v13; // ecx
  _DWORD *v14; // eax
  int v15; // eax
  int v16; // eax
  void *v17; // eax
  int v18; // eax
  int v19; // ecx
  int v20; // eax
  int v21; // ecx
  void *v22; // eax
  int v23; // ecx
  int v24; // eax
  _DWORD *v25; // eax
  int v26; // eax
  int v27; // eax
  VARIANTARG *v28; // eax
  int v29; // ecx
  int v30; // eax
  int v31; // eax
  int v32; // eax
  int v33; // eax
  void *v34; // eax
  int v35; // eax
  int v36; // ecx
  int v37; // esi
  _DWORD *v38; // eax
  int v39; // eax
  int v40; // eax
  int v41; // eax
  int v42; // eax
  int v43; // eax
  void *v44; // eax
  int v45; // eax
  int v46; // ecx
  int v47; // eax
  int v48; // ecx
  void *v49; // eax
  _DWORD *v50; // eax
  int v51; // eax
  int v52; // eax
  int v53; // eax
  int v54; // eax
  int v55; // [esp-20h] [ebp-12Ch]
  int v56; // [esp-20h] [ebp-12Ch]
  int v57; // [esp-1Ch] [ebp-128h] BYREF
  int v58; // [esp-18h] [ebp-124h]
  int *v59; // [esp-14h] [ebp-120h]
  VARIANTARG v60; // [esp-10h] [ebp-11Ch] BYREF
  VARIANTARG v61; // [esp+Ch] [ebp-100h] BYREF
  VARIANTARG v62; // [esp+1Ch] [ebp-F0h] BYREF
  VARIANTARG v63; // [esp+2Ch] [ebp-E0h] BYREF
  VARIANTARG v64; // [esp+3Ch] [ebp-D0h] BYREF
  VARIANTARG v65; // [esp+4Ch] [ebp-C0h] BYREF
  VARIANTARG v66; // [esp+5Ch] [ebp-B0h] BYREF
  VARIANTARG v67; // [esp+6Ch] [ebp-A0h] BYREF
  VARIANTARG v68; // [esp+7Ch] [ebp-90h] BYREF
  VARIANTARG pvarg; // [esp+8Ch] [ebp-80h] BYREF
  VARIANTARG pvargDest; // [esp+9Ch] [ebp-70h] BYREF
  VARIANTARG v71; // [esp+ACh] [ebp-60h] BYREF
  VARIANTARG v72; // [esp+BCh] [ebp-50h] BYREF
  int v73; // [esp+CCh] [ebp-40h] BYREF
  int v74; // [esp+D0h] [ebp-3Ch] BYREF
  int v75; // [esp+D4h] [ebp-38h] BYREF
  char v76[4]; // [esp+D8h] [ebp-34h] BYREF
  int v77; // [esp+DCh] [ebp-30h] BYREF
  int v78; // [esp+E0h] [ebp-2Ch] BYREF
  _DWORD *v79; // [esp+E4h] [ebp-28h]
  int *v80; // [esp+E8h] [ebp-24h]
  int v81; // [esp+ECh] [ebp-20h]
  VARIANTARG *v82; // [esp+F0h] [ebp-1Ch]
  int v83; // [esp+F4h] [ebp-18h]
  int v84; // [esp+F8h] [ebp-14h]
  VARIANTARG *v85; // [esp+FCh] [ebp-10h] BYREF
  int v86; // [esp+108h] [ebp-4h]

  v2 = this; /*0x8f3bd6*/
  result = *(this + 264); /*0x8f3bd8*/
  v79 = this; /*0x8f3be1*/
  if ( result != -1 )
  {
    v83 = result + 9; /*0x8f3bf8*/
    sub_402FAB(a1: 0, a2: 3); /*0x8f3bfb*/
    v4 = v2[4] == 0; /*0x8f3c00*/
    v86 = 0; /*0x8f3c03*/
    if ( v4 ) /*0x8f3c06*/
      _com_issue_error(a1: -2147467261); /*0x8f3c0d*/
    IWzGr2DLayer::GetCanvas(a1: &v85, a2: &v62); /*0x8f3c20*/
    LOBYTE(v86) = 2; /*0x8f3c2c*/
    v5 = ZComAPI::ZComVariantCopy(pvarg: &v62); /*0x8f3c30*/
    if ( v5 < 0 ) /*0x8f3c38*/
      _com_issue_error(a1: v5); /*0x8f3c3b*/
    if ( v85 == 0 ) /*0x8f3c43*/
      _com_issue_error(a1: -2147467261); /*0x8f3c4a*/
    v6 = v85; /*0x8f3c5b*/
    v7 = (*(*&v85->vt + 140))(a1: v85, a2: 6, a3: v2[264] + a2, a4: v2[3] - 12, a5: 1, a6: -1); /*0x8f3c6c*/
    if ( v7 < 0 ) /*0x8f3c74*/
      _com_issue_errorex(a1: v7, a2: v6, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f3c7d*/
    v8 = v2[7] <= 0; /*0x8f3c82*/
    v81 = 0; /*0x8f3c85*/
    if ( !v8 )
    {
      v9 = v2 + 14; /*0x8f3c8e*/
      do
      {
        v4 = *(v9 - 2) == 1000; /*0x8f3c91*/
        v10 = v9[1]; /*0x8f3c98*/
        v84 = v10; /*0x8f3c9b*/
        if ( v4 )
        {
          sub_402F85(pvargDest: &v64, pvargSrc: &pvargSrc); /*0x8f3cb0*/
          LOBYTE(v86) = 3; /*0x8f3cbc*/
          sub_402F85(pvargDest: &v67, pvargSrc: &pvargSrc); /*0x8f3cc0*/
          v60.cyVal.Hi = &v64; /*0x8f3ccb*/
          v60.lVal = &v67; /*0x8f3cd2*/
          v60.decVal.Hi32 = *(v9 - 4); /*0x8f3cd3*/
          LOBYTE(v86) = 4; /*0x8f3cdc*/
          FontByType = CUIToolTip::GetFontByType(a1: v76, a2: v60.decVal.Hi32); /*0x8f3ce0*/
          LOBYTE(v86) = 5; /*0x8f3ce7*/
          v60.decVal.Hi32 = sub_4284A5(this: FontByType); /*0x8f3cf0*/
          v12 = sub_428226(a1: v9 - 3); /*0x8f3cf4*/
          *&v60.vt = v13; /*0x8f3cf9*/
          v82 = &v60; /*0x8f3cfc*/
          _bstr_t::_bstr_t(a1: v12); /*0x8f3d00*/
          v59 = (v83 + a2 - 2); /*0x8f3d0f*/
          v84 = v59; /*0x8f3d10*/
          v58 = (v2[3] - *(v9 - 6)) / 2; /*0x8f3d21*/
          LOBYTE(v86) = 5; /*0x8f3d22*/
          v14 = sub_414576(a1: &v85); /*0x8f3d26*/
          IWzCanvas::DrawTextA( /*0x8f3d2d*/
            this: v14,
            nLeft: v58,
            nTop: v59,
            sText: *&v60.vt,
            pFont: v60.decVal.Hi32,
            vAlpha: v60.plVal,
            vTabOrg: v60.cyVal.Hi);
          sub_45BAEE(a1: v76); /*0x8f3d35*/
          LOBYTE(v86) = 3; /*0x8f3d41*/
          v15 = ZComAPI::ZComVariantCopy(pvarg: &v67); /*0x8f3d45*/
          if ( v15 < 0 ) /*0x8f3d4d*/
            _com_issue_error(a1: v15); /*0x8f3d50*/
          LOBYTE(v86) = 2; /*0x8f3d5c*/
          v16 = ZComAPI::ZComVariantCopy(pvarg: &v64); /*0x8f3d60*/
          if ( v16 < 0 ) /*0x8f3d68*/
            _com_issue_error(a1: v16); /*0x8f3d6b*/
          if ( *v9 == 0 || **v9 == 0 ) /*0x8f3d7d*/
            goto LABEL_65; /*0x8f3d7d*/
          sub_402F85(pvargDest: &v63, pvargSrc: &pvargSrc); /*0x8f3d8a*/
          LOBYTE(v86) = 7; /*0x8f3d96*/
          sub_402F85(pvargDest: &v65, pvargSrc: &pvargSrc); /*0x8f3d9a*/
          LOBYTE(v86) = 8; /*0x8f3da6*/
          sub_402F85(pvargDest: &v66, pvargSrc: &pvargSrc); /*0x8f3daa*/
          v60.cyVal.Hi = &v63; /*0x8f3db5*/
          v60.lVal = &v65; /*0x8f3dbc*/
          v60.decVal.Hi32 = *(v9 - 1); /*0x8f3dbd*/
          LOBYTE(v86) = 9; /*0x8f3dc6*/
          v17 = CUIToolTip::GetFontByType(a1: &v73, a2: v60.decVal.Hi32); /*0x8f3dca*/
          LOBYTE(v86) = 10; /*0x8f3dd1*/
          v60.decVal.Hi32 = sub_4284A5(this: v17); /*0x8f3dda*/
          v18 = sub_428226(a1: v9); /*0x8f3ddd*/
          *&v60.vt = v19; /*0x8f3de2*/
          v82 = &v60; /*0x8f3de5*/
          _bstr_t::_bstr_t(a1: v18); /*0x8f3de9*/
          v59 = v84; /*0x8f3dee*/
          v58 = &v66; /*0x8f3df7*/
          LOBYTE(v86) = 11; /*0x8f3dfb*/
          v20 = sub_428226(a1: v9 - 3); /*0x8f3dff*/
          v57 = v21; /*0x8f3e04*/
          v80 = &v57; /*0x8f3e07*/
          _bstr_t::_bstr_t(a1: v20); /*0x8f3e0b*/
          v55 = *(v9 - 4); /*0x8f3e10*/
          LOBYTE(v86) = 12; /*0x8f3e19*/
          v22 = CUIToolTip::GetFontByType(a1: &v74, a2: v55); /*0x8f3e1d*/
          LOBYTE(v86) = 14; /*0x8f3e24*/
          sub_4284A8(this: v22); /*0x8f3e28*/
          v23 = sub_42782E(a1: v57, a2: v58); /*0x8f3e34*/
          v24 = v2[3] - *(v9 - 6); /*0x8f3e39*/
          LOBYTE(v86) = 15; /*0x8f3e3c*/
          v58 = v23 + v24 / 2; /*0x8f3e47*/
          v25 = sub_414576(a1: &v85); /*0x8f3e4b*/
          IWzCanvas::DrawTextA( /*0x8f3e52*/
            this: v25,
            nLeft: v58,
            nTop: v59,
            sText: *&v60.vt,
            pFont: v60.decVal.Hi32,
            vAlpha: v60.plVal,
            vTabOrg: v60.cyVal.Hi);
          LOBYTE(v86) = 10; /*0x8f3e5c*/
          if ( v74 != 0 ) /*0x8f3e60*/
            (*(*v74 + 8))(a1: v74); /*0x8f3e65*/
          LOBYTE(v86) = 9; /*0x8f3e6d*/
          if ( v73 != 0 ) /*0x8f3e71*/
            (*(*v73 + 8))(a1: v73); /*0x8f3e76*/
          LOBYTE(v86) = 8; /*0x8f3e80*/
          v26 = ZComAPI::ZComVariantCopy(pvarg: &v66); /*0x8f3e84*/
          if ( v26 < 0 ) /*0x8f3e8c*/
            _com_issue_error(a1: v26); /*0x8f3e8f*/
          LOBYTE(v86) = 7; /*0x8f3e9b*/
          v27 = ZComAPI::ZComVariantCopy(pvarg: &v65); /*0x8f3e9f*/
          if ( v27 < 0 ) /*0x8f3ea7*/
            _com_issue_error(a1: v27); /*0x8f3eaa*/
          LOBYTE(v86) = 2; /*0x8f3eaf*/
          v28 = &v63; /*0x8f3eb3*/
        }
        else
        {
          if ( v10 != 0 ) /*0x8f3ec0*/
          {
            sub_402FAB(a1: 255, a2: 3); /*0x8f3ed3*/
            v80 = v2[312]; /*0x8f3ede*/
            LOBYTE(v86) = 16; /*0x8f3ee6*/
            if ( v85 == 0 ) /*0x8f3eea*/
              _com_issue_error(a1: -2147467261); /*0x8f3ef1*/
            v29 = *&v85->vt; /*0x8f3eff*/
            v59 = v80; /*0x8f3f03*/
            v60 = v61; /*0x8f3f0c*/
            v58 = v83 + a2 + 2; /*0x8f3f17*/
            v57 = 10; /*0x8f3f18*/
            v82 = v85; /*0x8f3f1b*/
            v30 = (*(v29 + 128))( /*0x8f3f1e*/
                    a1: v85,
                    a2: 10,
                    a3: v58,
                    a4: v80,
                    a5: *&v61.vt,
                    a6: v61.decVal.Hi32,
                    a7: v61.lVal,
                    a8: v61.cyVal.Hi);
            if ( v30 < 0 ) /*0x8f3f26*/
              _com_issue_errorex(a1: v30, a2: v82, a3: _GUID_7600dc6c_9328_4bff_9624_5b0f5c01179e); /*0x8f3f31*/
            LOBYTE(v86) = 2; /*0x8f3f3d*/
            v31 = ZComAPI::ZComVariantCopy(pvarg: &v61); /*0x8f3f41*/
            if ( v31 < 0 ) /*0x8f3f49*/
              _com_issue_error(a1: v31); /*0x8f3f4c*/
            v2 = v79; /*0x8f3f51*/
            v10 = v84; /*0x8f3f54*/
          }
          VariantInit(&pvarg); /*0x8f3f5b*/
          v32 = ZtlTaskMemFreeImp(pvargDest: &pvarg, pvargSrc: &pvargSrc); /*0x8f3f6a*/
          if ( v32 < 0 ) /*0x8f3f73*/
            _com_issue_error(a1: v32); /*0x8f3f76*/
          LOBYTE(v86) = 17; /*0x8f3f7f*/
          VariantInit(pvarg: &pvargDest); /*0x8f3f83*/
          v33 = ZtlTaskMemFreeImp(&pvargDest, pvargSrc: &pvargSrc); /*0x8f3f92*/
          if ( v33 < 0 ) /*0x8f3f9b*/
            _com_issue_error(a1: v33); /*0x8f3f9e*/
          v60.cyVal.Hi = &pvarg; /*0x8f3fa6*/
          v60.lVal = &pvargDest; /*0x8f3faa*/
          v60.decVal.Hi32 = *(v9 - 4); /*0x8f3fab*/
          LOBYTE(v86) = 18; /*0x8f3fb4*/
          v34 = CUIToolTip::GetFontByType(a1: &v77, a2: v60.decVal.Hi32); /*0x8f3fb8*/
          LOBYTE(v86) = 19; /*0x8f3fbf*/
          v60.decVal.Hi32 = sub_4284A5(this: v34); /*0x8f3fc8*/
          v35 = sub_428226(a1: v9 - 3); /*0x8f3fcc*/
          *&v60.vt = v36; /*0x8f3fd1*/
          v82 = &v60; /*0x8f3fd4*/
          _bstr_t::_bstr_t(a1: v35); /*0x8f3fd8*/
          v59 = (v83 + a2 - 2); /*0x8f3feb*/
          v84 = v59; /*0x8f3fec*/
          v37 = v10 != 0 ? 6 : 0;
          v58 = v37 + 10; /*0x8f3ff5*/
          LOBYTE(v86) = 19; /*0x8f3ff9*/
          v38 = sub_414576(a1: &v85); /*0x8f3ffd*/
          IWzCanvas::DrawTextA( /*0x8f4004*/
            this: v38,
            nLeft: v58,
            nTop: v59,
            sText: *&v60.vt,
            pFont: v60.decVal.Hi32,
            vAlpha: v60.plVal,
            vTabOrg: v60.cyVal.Hi);
          LOBYTE(v86) = 18; /*0x8f400e*/
          if ( v77 != 0 ) /*0x8f4012*/
            (*(*v77 + 8))(a1: v77); /*0x8f4017*/
          LOBYTE(v86) = 17; /*0x8f401e*/
          v39 = ZComAPI::ZComVariantCopy(pvarg: &pvargDest); /*0x8f4022*/
          if ( v39 < 0 ) /*0x8f402a*/
            _com_issue_error(a1: v39); /*0x8f402d*/
          LOBYTE(v86) = 2; /*0x8f4036*/
          v40 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f403a*/
          if ( v40 < 0 ) /*0x8f4042*/
            _com_issue_error(a1: v40); /*0x8f4045*/
          if ( *v9 == 0 || **v9 == 0 ) /*0x8f4057*/
            goto LABEL_65; /*0x8f4057*/
          VariantInit(pvarg: &v68); /*0x8f4064*/
          v41 = ZtlTaskMemFreeImp(pvargDest: &v68, pvargSrc: &pvargSrc); /*0x8f4076*/
          if ( v41 < 0 ) /*0x8f407f*/
            _com_issue_error(a1: v41); /*0x8f4082*/
          LOBYTE(v86) = 21; /*0x8f408b*/
          VariantInit(pvarg: &v72); /*0x8f408f*/
          v42 = ZtlTaskMemFreeImp(pvargDest: &v72, pvargSrc: &pvargSrc); /*0x8f409e*/
          if ( v42 < 0 ) /*0x8f40a7*/
            _com_issue_error(a1: v42); /*0x8f40aa*/
          LOBYTE(v86) = 22; /*0x8f40b3*/
          VariantInit(pvarg: &v71); /*0x8f40b7*/
          v43 = ZtlTaskMemFreeImp(pvargDest: &v71, pvargSrc: &pvargSrc); /*0x8f40c6*/
          if ( v43 < 0 ) /*0x8f40cf*/
            _com_issue_error(a1: v43); /*0x8f40d2*/
          v60.cyVal.Hi = &v68; /*0x8f40dd*/
          v60.lVal = &v72; /*0x8f40e1*/
          v60.decVal.Hi32 = *(v9 - 1); /*0x8f40e2*/
          LOBYTE(v86) = 23; /*0x8f40eb*/
          v44 = CUIToolTip::GetFontByType(a1: &v78, a2: v60.decVal.Hi32); /*0x8f40ef*/
          LOBYTE(v86) = 24; /*0x8f40f6*/
          v60.decVal.Hi32 = sub_4284A5(this: v44); /*0x8f40ff*/
          v45 = sub_428226(a1: v9); /*0x8f4102*/
          *&v60.vt = v46; /*0x8f4107*/
          v82 = &v60; /*0x8f410a*/
          _bstr_t::_bstr_t(a1: v45); /*0x8f410e*/
          v59 = v84; /*0x8f4113*/
          v58 = &v71; /*0x8f4119*/
          LOBYTE(v86) = 25; /*0x8f411d*/
          v47 = sub_428226(a1: v9 - 3); /*0x8f4121*/
          v57 = v48; /*0x8f4126*/
          v80 = &v57; /*0x8f4129*/
          _bstr_t::_bstr_t(a1: v47); /*0x8f412d*/
          v56 = *(v9 - 4); /*0x8f4132*/
          LOBYTE(v86) = 26; /*0x8f413b*/
          v49 = CUIToolTip::GetFontByType(a1: &v75, a2: v56); /*0x8f413f*/
          LOBYTE(v86) = 28; /*0x8f4146*/
          sub_4284A8(this: v49); /*0x8f414a*/
          v58 = v37 + sub_42782E(a1: v57, a2: v58) + 10; /*0x8f415a*/
          LOBYTE(v86) = 29; /*0x8f415e*/
          v50 = sub_414576(a1: &v85); /*0x8f4162*/
          IWzCanvas::DrawTextA( /*0x8f4169*/
            this: v50,
            nLeft: v58,
            nTop: v59,
            sText: *&v60.vt,
            pFont: v60.decVal.Hi32,
            vAlpha: v60.plVal,
            vTabOrg: v60.cyVal.Hi);
          LOBYTE(v86) = 24; /*0x8f4173*/
          if ( v75 != 0 ) /*0x8f4177*/
            (*(*v75 + 8))(a1: v75); /*0x8f417c*/
          LOBYTE(v86) = 23; /*0x8f4184*/
          if ( v78 != 0 ) /*0x8f4188*/
            (*(*v78 + 8))(a1: v78); /*0x8f418d*/
          LOBYTE(v86) = 22; /*0x8f4194*/
          v51 = ZComAPI::ZComVariantCopy(pvarg: &v71); /*0x8f4198*/
          if ( v51 < 0 ) /*0x8f41a0*/
            _com_issue_error(a1: v51); /*0x8f41a3*/
          LOBYTE(v86) = 21; /*0x8f41ac*/
          v52 = ZComAPI::ZComVariantCopy(pvarg: &v72); /*0x8f41b0*/
          if ( v52 < 0 ) /*0x8f41b8*/
            _com_issue_error(a1: v52); /*0x8f41bb*/
          LOBYTE(v86) = 2; /*0x8f41c0*/
          v28 = &v68; /*0x8f41c4*/
        }
        v53 = ZComAPI::ZComVariantCopy(pvarg: v28); /*0x8f41cb*/
        if ( v53 < 0 ) /*0x8f41d3*/
          _com_issue_error(a1: v53); /*0x8f41d6*/
LABEL_65:
        v54 = *(v9 - 5); /*0x8f41db*/
        ++v81; /*0x8f41e1*/
        v83 += v54 + 4; /*0x8f41e8*/
        v9 += 8; /*0x8f41ee*/
      }
      while ( v81 < v2[7] );
    }
    result = v85; /*0x8f41fc*/
    v86 = -1; /*0x8f41ff*/
    if ( v85 != 0 ) /*0x8f4205*/
      return (*(*&v85->vt + 8))(a1: v85); /*0x8f420a*/
  }
  return result; /*0x8f420d*/
}