int __thiscall sub_8F4535(_DWORD *this, int a2, int a3, int a4, int a5, int a6, int a7, int a8, int *a9)
{
  bool v10; // zf
  int *Canvas; // esi
  int v12; // ecx
  int v13; // esi
  int v14; // eax
  int v16; // [esp-28h] [ebp-58h] BYREF
  int v17; // [esp-24h] [ebp-54h]
  int v18; // [esp-20h] [ebp-50h]
  int v19; // [esp-1Ch] [ebp-4Ch]
  int v20; // [esp-18h] [ebp-48h]
  int v21; // [esp-14h] [ebp-44h]
  int v22; // [esp-10h] [ebp-40h] BYREF
  _DWORD *v23; // [esp-Ch] [ebp-3Ch] BYREF
  int v24; // [esp-8h] [ebp-38h]
  int *v25; // [esp-4h] [ebp-34h]
  VARIANTARG pvarg; // [esp+Ch] [ebp-24h] BYREF
  int v27; // [esp+1Ch] [ebp-14h] BYREF
  int v28; // [esp+20h] [ebp-10h]
  int v29; // [esp+2Ch] [ebp-4h]

  v28 = 0; /*0x8f4549*/
  v29 = 0; /*0x8f4551*/
  if ( a7 != 0 ) /*0x8f4555*/
  {
    sub_402FAB(a1: 0, a2: 3); /*0x8f455d*/
    v28 = 1; /*0x8f4562*/
    v10 = *(this + 4) == 0; /*0x8f4569*/
    LOBYTE(v29) = 1; /*0x8f456c*/
    if ( v10 ) /*0x8f4570*/
      _com_issue_error(a1: -2147467261); /*0x8f4577*/
    Canvas = IWzGr2DLayer::GetCanvas(a1: &v27, a2: &pvarg); /*0x8f458c*/
    v28 = 3; /*0x8f458e*/
    v29 = 2; /*0x8f4595*/
  }
  else
  {
    a7 = 0; /*0x8f459a*/
    v28 = 4; /*0x8f459d*/
    Canvas = &a7; /*0x8f45a4*/
    v29 = 3; /*0x8f45a7*/
  }
  v25 = a9; /*0x8f45ae*/
  v24 = a8; /*0x8f45b1*/
  v23 = this; /*0x8f45b4*/
  a9 = &v23; /*0x8f45b7*/
  get_basic_font(a1: &v23, fType: 9); /*0x8f45bd*/
  a9 = &v22; /*0x8f45c8*/
  sub_42847D(a1: &a6); /*0x8f45cc*/
  v21 = a5; /*0x8f45d1*/
  v20 = 4; /*0x8f45d4*/
  v19 = a4; /*0x8f45d6*/
  v18 = a3; /*0x8f45d9*/
  v17 = a2; /*0x8f45dc*/
  v16 = v12; /*0x8f45df*/
  a9 = &v16; /*0x8f45e2*/
  sub_4281DD(a1: Canvas); /*0x8f45e6*/
  v13 = sub_8E40E4(a1: v16, a2: v17, a3: v18, a4: v19, a5: v20, a6: v21, a7: v22, a8: v23, a9: v24, a10: v25); /*0x8f45f7*/
  v29 = 2; /*0x8f45f9*/
  if ( (v28 & 4) != 0 ) /*0x8f45fc*/
  {
    v28 &= ~4u; /*0x8f4601*/
    if ( a7 != 0 ) /*0x8f4607*/
      (*(*a7 + 8))(a1: a7); /*0x8f460c*/
  }
  v29 = 1; /*0x8f4612*/
  if ( (v28 & 2) != 0 ) /*0x8f4619*/
  {
    v28 &= ~2u; /*0x8f461e*/
    if ( v27 != 0 ) /*0x8f4624*/
      (*(*v27 + 8))(a1: v27); /*0x8f4629*/
  }
  v29 = 0; /*0x8f4630*/
  if ( (v28 & 1) != 0 ) /*0x8f4633*/
  {
    v14 = ZComAPI::ZComVariantCopy(&pvarg); /*0x8f4639*/
    if ( v14 < 0 ) /*0x8f4641*/
      _com_issue_error(a1: v14); /*0x8f4644*/
  }
  v29 = -1; /*0x8f464c*/
  if ( a6 != 0 ) /*0x8f4652*/
    (*(*a6 + 8))(a1: a6); /*0x8f4657*/
  return v13; /*0x8f465a*/
}