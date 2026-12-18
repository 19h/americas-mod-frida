
// ===== 1441c5e80
__int64 __fastcall sub_1441C5E80(__int64 a1, __int64 a2, unsigned int a3, unsigned __int8 a4)
{
  __int64 v7; // r14
  unsigned int v8; // r12d
  unsigned int v9; // ebp
  __m128 v10; // xmm7
  unsigned int v11; // r13d
  unsigned int v12; // r15d
  __m128i v13; // xmm0
  unsigned __int128 v14; // xmm6
  double v15; // xmm0_8
  unsigned __int128 v16; // kr10_16
  __m128 v17; // xmm0
  unsigned int *v18; // rax
  __int64 v19; // r8

  v7 = a1 + 208;
  if ( *(_BYTE *)(a1 + 276) != (_BYTE)a3 )
  {
    sub_140A04C00(a1 + 208, a3);
    *(_BYTE *)(a1 + 344) &= ~1u;
  }
  v8 = *(_DWORD *)(a2 + 44);
  v9 = 0;
  if ( v8 != 0 )
  {
    v10 = _mm_set1_ps(-0.0);
    v11 = 0;
    v12 = dword_14A9B3F50 | 8;
    do
    {
      *(double *)v13.m128i_i64 = sub_1441C5FA0(a2, v9);
      v14 = (unsigned __int128)v13;
      v15 = sub_144DB8640(v7, v9, v12);
      v16 = v14;
      *((float *)&v16 + 1) = *(float *)&v15;
      v17 = _mm_max_ps((__m128)(v16 ^ *(_OWORD *)&v10), (__m128)v16);
      if ( v17.m128_f32[0] > _mm_movehdup_ps(v17).m128_f32[0] )
      {
        v18 = (unsigned int *)sub_1441C6020(v8, *(_QWORD *)(a2 + 48), v9);
        sub_1443A25F0(v7, v9, v19, *v18);
        *(_BYTE *)(a1 + 344) |= 1u;
        LOBYTE(v11) = 1;
        v8 = *(_DWORD *)(a2 + 44);
      }
      ++v9;
    }
    while ( v9 < v8 );
    if ( (a4 & (unsigned __int8)v11) != 0 )
    {
      sub_1441C6040(a1, a2, 1);
      LOBYTE(v11) = 1;
    }
  }
  else
  {
    v11 = 0;
  }
  LOBYTE(v11) = v11 & 1;
  return v11;
}

// ===== 1441c6040
__int64 __fastcall sub_1441C6040(__int64 a1, __int64 a2, int a3)
{
  __int64 v3; // rsi
  __int64 v4; // rbx
  __int64 result; // rax
  _QWORD v6[2]; // [rsp+28h] [rbp-30h] BYREF
  int v7; // [rsp+38h] [rbp-20h]

  if ( a3 == 1 )
  {
    if ( (*(_BYTE *)(a1 + 344) & 2) == 0 || *(_BYTE *)(a1 + 277) != 1 || (*(_BYTE *)(a1 + 278) & 1) != 0 )
      return result;
    a3 = 1;
  }
  v6[0] = a2;
  v6[1] = a1;
  v7 = a3;
  if ( *(_DWORD *)(a1 + 52) != 0 )
  {
    v3 = *(_QWORD *)(a1 + 56);
    v4 = 32LL * *(unsigned int *)(a1 + 52);
    do
    {
      result = (*(__int64 (__fastcall **)(__int64, _QWORD *))(v3 + 24))(v3, v6);
      v3 += 32;
      v4 -= 32;
    }
    while ( v4 != 0 );
  }
  return result;
}

// ===== 1441cb9e0
void __fastcall sub_1441CB9E0()
{
  __int128 v0; // xmm6
  __int128 v1; // xmm7
  __int64 v2; // rax
  __int64 v3; // r8
  __int64 v4; // rcx
  _DWORD *v5; // rsi
  __int64 v6; // rbp
  __int64 v7; // rcx
  __int64 v8; // r13
  int v9; // eax
  __int64 v10; // rdx
  int v11; // r9d
  _QWORD *ThreadLocalStoragePointer; // rcx
  int v13; // xmm7_4
  int v14; // [rsp+30h] [rbp-88h] BYREF
  int v15; // [rsp+34h] [rbp-84h] BYREF
  __int64 v16; // [rsp+38h] [rbp-80h] BYREF
  unsigned int v17; // [rsp+44h] [rbp-74h]
  __int128 v18; // [rsp+50h] [rbp-68h]
  __int128 v19; // [rsp+60h] [rbp-58h]

  v19 = v1;
  v18 = v0;
  if ( word_14AB7A248 != 0 )
  {
    v5 = (_DWORD *)qword_14AB7A240;
    v6 = 16 * (unsigned int)(unsigned __int16)word_14AB7A248;
    do
    {
      v15 = *v5 >> 8;
      sub_145091FF0(&dword_14AB77E80, &v16, &v15);
      v7 = v16 + 1936LL * (v17 >> 4);
      v8 = 120LL * (v17 & 0xF) + v7 + 24;
      v9 = v5[1];
      if ( (v9 & 0x20) != 0 || (*(_BYTE *)(120LL * (v17 & 0xF) + v7 + 132) & 1) == 0 )
      {
        sub_1441CC1A0(120LL * (v17 & 0xF) + v7 + 24, v5);
        v9 = v5[1];
      }
      if ( (v9 & 0x20) == 0 )
      {
        sub_1441CC320(v8, v5);
        ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
        v13 = *(float *)(v8 + 68);
        if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
          sub_1455DB994(ThreadLocalStoragePointer, v10);
        v14 = v5[1];
        sub_1441CBDA0((unsigned int)&unk_14AB77C68, *v5, (unsigned int)&v14, v11, v13);
      }
      sub_1411FC2F0(v8);
      v5 += 4;
      v6 -= 16;
    }
    while ( v6 != 0 );
  }
  if ( dword_14AB7A250 != 0 )
  {
    v2 = qword_14AB7A260;
    v3 = 0;
    v4 = 80LL * (unsigned int)dword_14AB7A250;
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3)) )
        *(_BYTE *)(v2 + v3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 1)) )
        *(_BYTE *)(v2 + v3 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 2)) )
        *(_BYTE *)(v2 + v3 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 3)) )
        *(_BYTE *)(v2 + v3 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 4)) )
        *(_BYTE *)(v2 + v3 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 5)) )
        *(_BYTE *)(v2 + v3 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 6)) )
        *(_BYTE *)(v2 + v3 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 7)) )
        *(_BYTE *)(v2 + v3 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 8)) )
        *(_BYTE *)(v2 + v3 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 9)) )
        *(_BYTE *)(v2 + v3 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 10)) )
        *(_BYTE *)(v2 + v3 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 11)) )
        *(_BYTE *)(v2 + v3 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 12)) )
        *(_BYTE *)(v2 + v3 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 13)) )
        *(_BYTE *)(v2 + v3 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 14)) )
        *(_BYTE *)(v2 + v3 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v2 + v3 + 15)) )
        *(_BYTE *)(v2 + v3 + 15) = 0x80;
      v3 += 80;
    }
    while ( v4 != v3 );
  }
  dword_14AB7A254 = 0;
}

// ===== 1441cc1a0
char __fastcall sub_1441CC1A0(__int64 a1, unsigned __int64 a2)
{
  unsigned int v2; // eax
  int v5; // r14d
  __int64 v6; // r14
  __int64 v7; // rbx
  __int64 v8; // r12
  __int64 v9; // r15
  __int64 v10; // rbp
  _QWORD *v11; // r13
  _QWORD *ThreadLocalStoragePointer; // rcx
  void *v13; // rcx
  __int64 v14; // rbx
  _QWORD *v15; // rcx
  char v16; // al
  bool v17; // dl
  char result; // al

  v2 = *(_DWORD *)(a1 + 76);
  if ( v2 == *(_DWORD *)(a1 + 72) )
  {
    v5 = 1;
    if ( v2 >= 2 )
      v5 = v2 >> 1;
    v6 = v2 + v5;
    v7 = sub_144D9C140(4, 16 * v6);
    if ( *(_DWORD *)(a1 + 76) != 0 )
    {
      v8 = *(_QWORD *)(a1 + 80);
      v9 = 16LL * *(unsigned int *)(a1 + 76);
      v10 = 0;
      v11 = (_QWORD *)(*(_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + 5192LL);
      do
      {
        if ( v10 + v7 != 0 )
        {
          *(_DWORD *)(v7 + v10) = *(_DWORD *)(v8 + v10);
          ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
          if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
            sub_1455DB994(ThreadLocalStoragePointer, a2);
          if ( *v11 == 0 )
            *(_DWORD *)(v7 + v10 + 4) = 0;
          *(_DWORD *)(v7 + v10 + 4) = *(_DWORD *)(v8 + v10 + 4);
          *(_QWORD *)(v7 + v10 + 8) = *(_QWORD *)(v8 + v10 + 8);
        }
        v10 += 16;
      }
      while ( v9 != v10 );
    }
    v13 = *(void **)(a1 + 80);
    if ( v13 != nullptr )
      operator delete(v13, a2);
    *(_QWORD *)(a1 + 80) = v7;
    *(_DWORD *)(a1 + 72) = v6;
    v2 = *(_DWORD *)(a1 + 76);
  }
  else
  {
    v7 = *(_QWORD *)(a1 + 80);
  }
  *(_DWORD *)(a1 + 76) = v2 + 1;
  if ( v7 != 0 )
  {
    v14 = 16LL * v2 + v7;
    *(_DWORD *)v14 = *(_DWORD *)a2;
    v15 = NtCurrentTeb()->ThreadLocalStoragePointer;
    if ( *(_BYTE *)(v15[TlsIndex] + 8LL) == 0 )
      sub_1455DB994(v15, a2);
    if ( *(_QWORD *)(*(_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + 5192LL) == 0 )
      *(_DWORD *)(v14 + 4) = 0;
    *(_DWORD *)(v14 + 4) = *(_DWORD *)(a2 + 4);
    *(_QWORD *)(v14 + 8) = *(_QWORD *)(a2 + 8);
  }
  v16 = *(_BYTE *)(a1 + 108);
  v17 = true;
  if ( (v16 & 1) == 0 )
    v17 = (*(_BYTE *)(a2 + 4) & 0x20) != 0;
  result = v17 | v16 & 0xFE;
  *(_BYTE *)(a1 + 108) = result;
  return result;
}

// ===== 1441cbcc0
void sub_1441CBCC0()
{
  __int64 v0; // r15
  __int64 v1; // r14
  __int64 v2; // r12
  unsigned __int64 v3; // rdx
  __int64 v4; // rax
  __int64 v5; // rcx
  bool v6; // cf
  __int64 v7; // r13
  void *v8; // rcx
  int v9; // [rsp+24h] [rbp-54h] BYREF
  __int64 v10; // [rsp+28h] [rbp-50h] BYREF
  unsigned int v11; // [rsp+34h] [rbp-44h]

  if ( word_14AB7A248 != 0 )
  {
    v0 = qword_14AB7A240;
    v1 = 16 * (unsigned int)(unsigned __int16)word_14AB7A248;
    v2 = 0;
    do
    {
      v9 = *(_DWORD *)(v0 + v2) >> 8;
      sub_145091FF0(&dword_14AB77E80, &v10, &v9);
      v4 = 120LL * (v11 & 0xF);
      v5 = v10 + 1936LL * (v11 >> 4);
      *(__m128i *)(v4 + v5 + 80) = *(__m128i *)(v4 + v5 + 64);
      v6 = *(_DWORD *)(v4 + v5 + 96) < 0x11u;
      *(_DWORD *)(v4 + v5 + 100) = 0;
      if ( !v6 )
      {
        v7 = v4 + v5 + 24;
        v8 = *(void **)(v4 + v5 + 104);
        if ( v8 != nullptr )
          operator delete(v8, v3);
        *(_QWORD *)(v7 + 80) = 0;
        *(_DWORD *)(v7 + 72) = 0;
      }
      v2 += 16;
    }
    while ( v1 != v2 );
  }
  word_14AB7A248 = 0;
}
