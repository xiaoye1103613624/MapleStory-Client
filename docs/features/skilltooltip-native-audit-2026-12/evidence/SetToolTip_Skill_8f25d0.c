int *__thiscall CUIToolTip::SetToolTip_Skill(int this, int *arg0, int *a3, int *a4, int a5)
{
  int *result; // eax
  int v7; // eax
  int v8; // ecx
  int v9; // eax
  int v10; // ebx
  int v11; // eax
  int v12; // edi
  int v13; // ebx
  int v14; // eax
  int v15; // eax
  int SkillLevel; // eax
  _DWORD *Instance; // eax
  char *v18; // eax
  int v19; // ecx
  int v20; // ecx
  int LevelData; // eax
  char *v22; // eax
  int v23; // eax
  _DWORD *v24; // eax
  char *v25; // eax
  int v26; // ecx
  int v27; // ecx
  int v28; // eax
  char *v29; // eax
  VARIANTARG *v30; // ecx
  int v31; // eax
  VARIANTARG *v32; // eax
  _DWORD *v33; // eax
  int *String; // eax
  int v35; // ecx
  int v36; // eax
  int v37; // eax
  int *v38; // ecx
  int v39; // edi
  _DWORD *v40; // eax
  char **v41; // eax
  char *v42; // eax
  int v43; // ecx
  int v44; // eax
  int v45; // ecx
  bool v46; // zf
  _DWORD *v47; // eax
  char *v48; // eax
  size_t v49; // ecx
  int v50; // eax
  int wReserved1; // [esp-10h] [ebp-5Ch] BYREF
  int wReserved3; // [esp-Ch] [ebp-58h] BYREF
  int p_a2; // [esp-8h] [ebp-54h]
  VARIANTARG *v54[4]; // [esp-4h] [ebp-50h] BYREF
  VARIANTARG pvarg; // [esp+Ch] [ebp-40h] BYREF
  int v56; // [esp+1Ch] [ebp-30h] BYREF
  int v57; // [esp+20h] [ebp-2Ch]
  int *v58; // [esp+24h] [ebp-28h]
  int v59; // [esp+28h] [ebp-24h] BYREF
  int *p_wReserved1; // [esp+2Ch] [ebp-20h] BYREF
  int a2; // [esp+30h] [ebp-1Ch] BYREF
  int v62; // [esp+34h] [ebp-18h] BYREF
  int *v63; // [esp+38h] [ebp-14h] BYREF
  char v64[4]; // [esp+3Ch] [ebp-10h] BYREF
  int v65; // [esp+48h] [ebp-4h]

  if ( *(this + 16) == 0 || *(this + 20) != arg0 || (result = a3, *(this + 24) != a3) )
  {
    p_wReserved1 = is_skill_need_master_level(a1: *a4); /*0x8f260f*/
    CUIToolTip::GetFontByType(a1: &v63, a2: 7); /*0x8f261e*/
    v65 = 0; /*0x8f262b*/
    sub_402F85(pvargDest: &pvarg, pvargSrc: &pvargSrc); /*0x8f262e*/
    v54[0] = &pvarg; /*0x8f2636*/
    p_a2 = 218; /*0x8f263a*/
    LOBYTE(v65) = 1; /*0x8f2642*/
    v7 = sub_428226(a1: a4 + 2); /*0x8f2646*/
    wReserved3 = v8; /*0x8f264b*/
    v58 = &wReserved3; /*0x8f264e*/
    _bstr_t::_bstr_t(a1: v7); /*0x8f2652*/
    LOBYTE(v65) = 1; /*0x8f265a*/
    sub_4284A8(this: &v63); /*0x8f265e*/
    *v64 = sub_8EF623(a1: wReserved3, a2: p_a2, a3: v54[0]) - 4; /*0x8f266f*/
    if ( *v64 <= 0 ) /*0x8f2672*/
      *v64 = 0; /*0x8f2674*/
    LOBYTE(v65) = 0; /*0x8f2677*/
    v9 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f267f*/
    if ( v9 < 0 ) /*0x8f2687*/
      _com_issue_error(a1: v9); /*0x8f268a*/
    v10 = a4[19]; /*0x8f2695*/
    v58 = v10; /*0x8f2698*/
    if ( v63 == 0 ) /*0x8f269b*/
      _com_issue_error(a1: -2147467261); /*0x8f26a2*/
    v11 = sub_485A45(a1: v63); /*0x8f26aa*/
    v12 = *v64 * (v11 + 4) + 128; /*0x8f26c1*/
    v13 = v10 != 0 ? 34 * v58 + 20 : 0;
    if ( v63 == 0 ) /*0x8f26d1*/
      _com_issue_error(a1: -2147467261); /*0x8f26d8*/
    v14 = sub_485A45(a1: v63); /*0x8f26e0*/
    CUIToolTip::SetBasicInfo(this, a2: 7, a3: 320, a4: v12 + v13, a5: *v64 * (v14 + 4) + 114); /*0x8f26fc*/
    v15 = *(CWvsContext::GetCharacterData(this: *dword_BE7918, a2: &v56) + 4); /*0x8f2710*/
    v54[0] = &a4; /*0x8f2716*/
    p_a2 = *a4; /*0x8f271a*/
    LOBYTE(v65) = 3; /*0x8f2723*/
    SkillLevel = CSkillInfo::GetSkillLevel(a1: v15, a2: p_a2, a3: &a4); /*0x8f2727*/
    LOBYTE(v65) = 0; /*0x8f272c*/
    *v64 = SkillLevel; /*0x8f2735*/
    if ( v57 != 0 ) /*0x8f2738*/
      sub_428C44(this: &v56, a2: 0); /*0x8f273e*/
    v62 = 0; /*0x8f2743*/
    LOBYTE(v65) = 4; /*0x8f2749*/
    if ( a5 != 0 ) /*0x8f274d*/
    {
      if ( *v64 > 0 ) /*0x8f275b*/
      {
        v54[0] = 674; /*0x8f2764*/
        p_a2 = &a2; /*0x8f2769*/
        Instance = StringPool::GetInstance(); /*0x8f276a*/
        v18 = *StringPool::GetString(this: Instance, result: p_a2, nIdx: v54[0]); /*0x8f2776*/
        LOBYTE(v65) = 5; /*0x8f277b*/
        ZXString<char>::Format(a1: &v62, a2: v18, a3: v64[0]); /*0x8f2784*/
        LOBYTE(v65) = 4; /*0x8f278f*/
        ZXString<char>::_Release(a1: &a2); /*0x8f2793*/
        v54[0] = 1001; /*0x8f2798*/
        p_a2 = 1; /*0x8f2799*/
        wReserved3 = v19; /*0x8f279b*/
        a2 = &wReserved3; /*0x8f27a1*/
        sub_428211(a1: &v62); /*0x8f27a5*/
        sub_8F37C5(a1: 17, a2: wReserved3, a3: p_a2, a4: v54[0]); /*0x8f27ae*/
        v54[0] = 1001; /*0x8f27b3*/
        p_a2 = 0; /*0x8f27b4*/
        wReserved3 = v20; /*0x8f27b5*/
        a2 = &wReserved3; /*0x8f27bb*/
        LevelData = SKILLENTRY::GetLevelData(a1: *v64); /*0x8f27c3*/
        v22 = sub_70583C(a1: LevelData); /*0x8f27ca*/
        ZXString<char>::ZXString<char>(this: &wReserved3, a2: v22, a3: 0xFFFFFFFF); /*0x8f27d2*/
        sub_8F37C5(a1: 18, a2: wReserved3, a3: p_a2, a4: v54[0]); /*0x8f27db*/
      }
      v23 = sub_4FB30C(this: a4); /*0x8f27e5*/
      if ( *v64 < v23 ) /*0x8f27ed*/
      {
        v54[0] = 675; /*0x8f27f6*/
        p_a2 = &a2; /*0x8f27fb*/
        v24 = StringPool::GetInstance(); /*0x8f27fc*/
        v25 = *StringPool::GetString(this: v24, result: p_a2, nIdx: v54[0]); /*0x8f280b*/
        LOBYTE(v65) = 6; /*0x8f2814*/
        ZXString<char>::Format(a1: &v62, a2: v25, a3: v64[0] + 1); /*0x8f2818*/
        LOBYTE(v65) = 4; /*0x8f2823*/
        ZXString<char>::_Release(a1: &a2); /*0x8f2827*/
        v54[0] = 1001; /*0x8f282c*/
        p_a2 = 1; /*0x8f282d*/
        wReserved3 = v26; /*0x8f282f*/
        a2 = &wReserved3; /*0x8f2835*/
        sub_428211(a1: &v62); /*0x8f2839*/
        sub_8F37C5(a1: 17, a2: wReserved3, a3: p_a2, a4: v54[0]); /*0x8f2842*/
        v54[0] = 1001; /*0x8f284a*/
        p_a2 = 0; /*0x8f284b*/
        wReserved3 = v27; /*0x8f284c*/
        a2 = &wReserved3; /*0x8f2852*/
        v28 = SKILLENTRY::GetLevelData(a1: *v64 + 1); /*0x8f2859*/
        v29 = sub_70583C(a1: v28); /*0x8f2860*/
        ZXString<char>::ZXString<char>(this: &wReserved3, a2: v29, a3: 0xFFFFFFFF); /*0x8f2868*/
        sub_8F37C5(a1: 18, a2: wReserved3, a3: p_a2, a4: v54[0]); /*0x8f2871*/
      }
    }
    CUIToolTip::MakeLayer(this, a2: &a3, a3: arg0, a4: a3, a5: 1, a6: 0, a7: 0, a8: -1610612672); /*0x8f288b*/
    if ( a3 != 0 ) /*0x8f2895*/
      (*(*a3 + 8))(a1: a3); /*0x8f289a*/
    v54[0] = v30; /*0x8f289d*/
    a3 = v54; /*0x8f28a0*/
    CUIToolTip::GetFontByType(a1: v54, a2: 1); /*0x8f28a8*/
    LOBYTE(v65) = 4; /*0x8f28b3*/
    v31 = sub_428226(a1: a4 + 1); /*0x8f28b7*/
    sub_8F4818(this, a2: 10, a3: v31, a4: v54[0]); /*0x8f28c1*/
    v32 = a4[43]; /*0x8f28c9*/
    a3 = v54; /*0x8f28d4*/
    v54[0] = v32; /*0x8f28d7*/
    if ( v32 != 0 ) /*0x8f28d9*/
      (*(*&v32->vt + 4))(a1: v32); /*0x8f28de*/
    sub_8F4347(a1: 10, a2: 32, a3: v54[0]); /*0x8f28e9*/
    a2 = 32; /*0x8f28f1*/
    if ( p_wReserved1 != 0 ) /*0x8f28f4*/
    {
      CWvsContext::GetCharacterData(this: *dword_BE7918, a2: &v56); /*0x8f2904*/
      if ( v57 != 0 ) /*0x8f290f*/
        sub_428C44(this: &v56, a2: 0); /*0x8f2915*/
      a3 = 0; /*0x8f2927*/
      a2 = 0; /*0x8f292a*/
      ZMap<long,long,long>::GetAt(a1: a4, a2: &a3); /*0x8f292d*/
      arg0 = 0; /*0x8f2932*/
      v54[0] = 3852; /*0x8f2938*/
      p_a2 = &p_wReserved1; /*0x8f293d*/
      LOBYTE(v65) = 8; /*0x8f293e*/
      v33 = StringPool::GetInstance(); /*0x8f2942*/
      String = StringPool::GetString(this: v33, result: p_a2, nIdx: v54[0]); /*0x8f2949*/
      v54[0] = a3; /*0x8f294e*/
      p_a2 = *String; /*0x8f2953*/
      LOBYTE(v65) = 9; /*0x8f2958*/
      ZXString<char>::Format(a1: &arg0, a2: p_a2, a3); /*0x8f295c*/
      LOBYTE(v65) = 8; /*0x8f2967*/
      ZXString<char>::_Release(a1: &p_wReserved1); /*0x8f296b*/
      if ( a3 != 0 || a5 != 0 ) /*0x8f2978*/
      {
        v54[0] = 1; /*0x8f297a*/
        p_a2 = 0; /*0x8f297c*/
        wReserved3 = 1; /*0x8f297d*/
        wReserved1 = v35; /*0x8f297f*/
        p_wReserved1 = &wReserved1; /*0x8f2982*/
        CUIToolTip::GetFontByType(a1: &wReserved1, a2: 7); /*0x8f298a*/
        LOBYTE(v65) = 8; /*0x8f2992*/
        v36 = sub_428226(a1: &arg0); /*0x8f2996*/
        sub_8F4535(a1: 87, a2: *(this + 12) - 20, a3: 32, a4: v36, a5: wReserved1, a6: wReserved3, a7: p_a2, a8: v54[0]); /*0x8f29a9*/
        v37 = 15; /*0x8f29b0*/
      }
      else
      {
        v37 = a2; /*0x8f29b3*/
      }
      a2 = v37 + 32; /*0x8f29bc*/
      LOBYTE(v65) = 4; /*0x8f29bf*/
      ZXString<char>::_Release(a1: &arg0); /*0x8f29c3*/
    }
    v38 = *a4; /*0x8f29cb*/
    if ( (*a4 == 12 || v38 == &dword_98968C || v38 == 20000012 || v38 == 20010012) && *v64 != 0 ) /*0x8f29f1*/
    {
      a3 = 0; /*0x8f29f7*/
      LOBYTE(v65) = 11; /*0x8f2a04*/
      v39 = *(CWvsContext::GetCharacterData(this: *dword_BE7918, a2: &v56) + 4); /*0x8f2a10*/
      if ( v57 != 0 ) /*0x8f2a13*/
      {
        sub_428C44(this: &v56, a2: 0); /*0x8f2a19*/
        v57 = 0; /*0x8f2a1e*/
      }
      v54[0] = 5193; /*0x8f2a24*/
      p_a2 = &arg0; /*0x8f2a29*/
      v40 = StringPool::GetInstance(); /*0x8f2a2a*/
      v41 = StringPool::GetString(this: v40, result: p_a2, nIdx: v54[0]); /*0x8f2a31*/
      v54[0] = *(v39 + 1495); /*0x8f2a36*/
      v42 = *v41; /*0x8f2a3c*/
      p_a2 = *(v39 + 1495); /*0x8f2a3e*/
      LOBYTE(v65) = 12; /*0x8f2a44*/
      ZXString<char>::Format(a1: &a3, a2: v42, a3: p_a2); /*0x8f2a4d*/
      LOBYTE(v65) = 11; /*0x8f2a58*/
      ZXString<char>::_Release(a1: &arg0); /*0x8f2a5c*/
      v54[0] = 1; /*0x8f2a61*/
      p_a2 = 0; /*0x8f2a63*/
      wReserved3 = 1; /*0x8f2a64*/
      wReserved1 = v43; /*0x8f2a66*/
      arg0 = &wReserved1; /*0x8f2a69*/
      CUIToolTip::GetFontByType(a1: &wReserved1, a2: 7); /*0x8f2a71*/
      LOBYTE(v65) = 11; /*0x8f2a79*/
      v44 = sub_428226(a1: &a3); /*0x8f2a7d*/
      sub_8F4535(a1: 87, a2: *(this + 12) - 20, a3: a2, a4: v44, a5: wReserved1, a6: wReserved3, a7: p_a2, a8: v54[0]); /*0x8f2a91*/
      LOBYTE(v65) = 4; /*0x8f2a96*/
    }
    else
    {
      a3 = 0; /*0x8f2aa9*/
      ZXString<char>::operator=(a1: a4 + 2); /*0x8f2aac*/
      v46 = a4[14] == 0; /*0x8f2ab4*/
      LOBYTE(v65) = 14; /*0x8f2ab7*/
      if ( !v46 ) /*0x8f2abb*/
      {
        CWvsContext::GetCharacterData(this: *dword_BE7918, a2: &v59); /*0x8f2acb*/
        if ( p_wReserved1 != 0 ) /*0x8f2ad6*/
          sub_428C44(this: &v59, a2: 0); /*0x8f2adc*/
        v56 = dword_B3BC38; /*0x8f2ae6*/
        v57 = dword_B3BC3C; /*0x8f2aee*/
        if ( sub_4E8821(a1: a4, a2: &v56) != 0 && dword_BF03B4(a1: &v56, a2: &dword_B3BC38) < 0 ) /*0x8f2b1c*/
        {
          dword_BF03B8(a1: &v56, a2: &pvarg); /*0x8f2b2a*/
          arg0 = 0; /*0x8f2b30*/
          v54[0] = 5488; /*0x8f2b36*/
          p_a2 = v64; /*0x8f2b3b*/
          LOBYTE(v65) = 15; /*0x8f2b3c*/
          v47 = StringPool::GetInstance(); /*0x8f2b40*/
          v48 = *StringPool::GetString(this: v47, result: p_a2, nIdx: v54[0]); /*0x8f2b50*/
          v54[0] = WORD1(pvarg.decVal.Lo64); /*0x8f2b52*/
          p_a2 = pvarg.uiVal; /*0x8f2b57*/
          wReserved3 = pvarg.wReserved3; /*0x8f2b5c*/
          wReserved1 = pvarg.wReserved1; /*0x8f2b61*/
          LOBYTE(v65) = 16; /*0x8f2b6c*/
          ZXString<char>::Format(a1: &arg0, a2: v48, a3: pvarg.vt); /*0x8f2b70*/
          LOBYTE(v65) = 15; /*0x8f2b7b*/
          ZXString<char>::_Release(a1: v64); /*0x8f2b7f*/
          if ( arg0 != 0 ) /*0x8f2b89*/
            v49 = *(arg0 - 1); /*0x8f2b8b*/
          else
            v49 = 0; /*0x8f2b90*/
          ZXString<char>::_Cat(a1: arg0, a2: v49); /*0x8f2b97*/
          LOBYTE(v65) = 14; /*0x8f2b9f*/
          ZXString<char>::_Release(a1: &arg0); /*0x8f2ba3*/
        }
      }
      v54[0] = 1; /*0x8f2ba8*/
      p_a2 = 0; /*0x8f2baa*/
      wReserved3 = 1; /*0x8f2bab*/
      wReserved1 = v45; /*0x8f2bad*/
      p_wReserved1 = &wReserved1; /*0x8f2bb0*/
      CUIToolTip::GetFontByType(a1: &wReserved1, a2: 7); /*0x8f2bb8*/
      LOBYTE(v65) = 14; /*0x8f2bc0*/
      v50 = sub_428226(a1: &a3); /*0x8f2bc4*/
      sub_8F4535(a1: 87, a2: *(this + 12) - 20, a3: a2, a4: v50, a5: wReserved1, a6: wReserved3, a7: p_a2, a8: v54[0]); /*0x8f2bd8*/
      LOBYTE(v65) = 4; /*0x8f2bdd*/
    }
    ZXString<char>::_Release(a1: &a3); /*0x8f2be4*/
    if ( a5 != 0 ) /*0x8f2bec*/
      sub_8F3BC3(a1: 0); /*0x8f2bf1*/
    sub_8F2C31(this, a2: v58, a3: a4); /*0x8f2bfe*/
    LOBYTE(v65) = 0; /*0x8f2c03*/
    ZXString<char>::_Release(a1: &v62); /*0x8f2c0a*/
    result = v63; /*0x8f2c0f*/
    v65 = -1; /*0x8f2c12*/
    if ( v63 != 0 ) /*0x8f2c18*/
      return (*(*v63 + 8))(a1: v63); /*0x8f2c1d*/
  }
  return result; /*0x8f2c20*/
}