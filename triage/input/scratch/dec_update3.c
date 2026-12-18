
// ===== 1441cbda0
__int64 __fastcall sub_1441CBDA0(_QWORD *a1, unsigned int a2, int *a3)
{
  __int128 v3; // xmm6
  __int128 v4; // xmm7
  _QWORD *ThreadLocalStoragePointer; // rdx
  _QWORD *v9; // r15
  int v10; // ebp
  __int64 result; // rax
  _QWORD *v12; // rcx
  __int64 v13; // rdx
  void *v14; // rcx
  __int64 v15; // rcx
  void (__fastcall *v16)(_QWORD, _QWORD); // r15
  __int64 v17; // rdx
  char v18; // al
  __int64 v19; // r12
  int v20; // [rsp+28h] [rbp-90h] BYREF
  _DWORD v21[3]; // [rsp+2Ch] [rbp-8Ch] BYREF
  _QWORD *v22; // [rsp+38h] [rbp-80h]
  unsigned __int64 v23; // [rsp+40h] [rbp-78h]
  _QWORD *v24; // [rsp+48h] [rbp-70h]
  _QWORD *v25; // [rsp+50h] [rbp-68h]
  char v26; // [rsp+58h] [rbp-60h]
  __int128 v27; // [rsp+60h] [rbp-58h]
  __int128 v28; // [rsp+70h] [rbp-48h]

  v28 = v4;
  v27 = v3;
  ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
  if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
    sub_1455DB994(a1, ThreadLocalStoragePointer);
  v10 = *a3;
  v22 = (_QWORD *)*a1;
  v9 = v22;
  v23 = (unsigned __int64)a1;
  v24 = nullptr;
  v25 = a1;
  v26 = -1;
  result = a1[3];
  *(_QWORD *)&v21[1] = result;
  a1[3] = &v21[1];
  if ( v9 != nullptr )
  {
    while ( 1 )
    {
      v12 = NtCurrentTeb()->ThreadLocalStoragePointer;
      if ( *(_BYTE *)(v12[TlsIndex] + 8LL) != 0
        || (sub_1455DB994(v12, ThreadLocalStoragePointer),
            *(_BYTE *)(*((_QWORD *)(v14 = NtCurrentTeb()->ThreadLocalStoragePointer) + (unsigned int)TlsIndex) + 8LL) != 0) )
      {
        v15 = *v9;
        v16 = (void (__fastcall *)(_QWORD, _QWORD))v9[1];
        if ( v15 != 0 )
          goto LABEL_7;
      }
      else
      {
        sub_1455DB994(v14, v13);
        v15 = *v9;
        v16 = (void (__fastcall *)(_QWORD, _QWORD))v9[1];
        v18 = *(_BYTE *)(*((_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + (unsigned int)TlsIndex) + 8LL);
        if ( v15 != 0 )
        {
          if ( v18 == 0 )
          {
            v19 = v15;
            sub_1455DB994(v15, v17);
            v15 = v19;
          }
LABEL_7:
          v21[0] = v10;
          ((void (__fastcall *)(__int64, _QWORD, _DWORD *))v16)(v15, a2, v21);
          goto LABEL_14;
        }
        if ( v18 == 0 )
          sub_1455DB994(0, v17);
      }
      v20 = v10;
      v16(a2, &v20);
LABEL_14:
      if ( (v26 & 1) != 0 )
      {
        if ( v22 != nullptr )
        {
          v9 = (_QWORD *)v22[2];
        }
        else
        {
          LOBYTE(ThreadLocalStoragePointer) = v23 < 2 || (v23 & 1) == 0;
          if ( (_BYTE)ThreadLocalStoragePointer != 0 )
          {
            v9 = nullptr;
            goto LABEL_21;
          }
          v23 &= ~1uLL;
          v9 = *(_QWORD **)v23;
        }
        v22 = v9;
      }
      else
      {
        v26 |= 1u;
        v9 = v22;
      }
LABEL_21:
      if ( v9 == v24 )
      {
        result = *(_QWORD *)a1[3];
        break;
      }
    }
  }
  a1[3] = result;
  return result;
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

// ===== 1441cc320
char __fastcall sub_1441CC320(__int64 a1, __int64 a2)
{
  __int64 v2; // rdx
  unsigned int v3; // eax
  __int64 v4; // rsi

  *(_DWORD *)(a1 + 40) = *(_DWORD *)a2;
  *(_DWORD *)(a1 + 44) = *(_DWORD *)(a2 + 4);
  v2 = *(_QWORD *)(a2 + 8);
  *(_QWORD *)(a1 + 48) = v2;
  LOBYTE(v3) = *(_BYTE *)(a1 + 108);
  if ( (v3 & 2) != 0
    && fmaxf(COERCE_FLOAT(HIDWORD(v2) ^ _mm_set1_epi32(0x80000000).m128i_u32[0]), *((float *)&v2 + 1)) < 0.000001f )
  {
    if ( *(_DWORD *)(a1 + 96) == 0 )
    {
LABEL_6:
      LOBYTE(v3) = v3 & 0xFD;
      *(_BYTE *)(a1 + 108) = v3;
      *(_DWORD *)(a1 + 96) = 0;
      return v3;
    }
    v4 = a1;
    v3 = sub_144E4BA80();
    if ( v3 >= *(_DWORD *)(v4 + 96) )
    {
      LOBYTE(v3) = *(_BYTE *)(v4 + 108);
      a1 = v4;
      goto LABEL_6;
    }
  }
  return v3;
}

// ===== 144db8710
void __fastcall sub_144DB8710(__int64 a1)
{
  __int64 v1; // rax
  __int64 v2; // r9
  __int64 v3; // rdx
  __int64 v4; // rax
  __int64 v5; // r9
  __int64 v6; // rdx
  __int64 v7; // rax
  __int64 v8; // r9
  __int64 v9; // rdx
  __int64 v10; // rax
  __int64 v11; // r9
  __int64 v12; // rdx

  if ( *(_DWORD *)(a1 + 768) != 0 )
  {
    v1 = *(_QWORD *)(a1 + 776);
    v2 = 0;
    v3 = 80LL * *(unsigned int *)(a1 + 768);
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2)) )
        *(_BYTE *)(v1 + v2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 1)) )
        *(_BYTE *)(v1 + v2 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 2)) )
        *(_BYTE *)(v1 + v2 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 3)) )
        *(_BYTE *)(v1 + v2 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 4)) )
        *(_BYTE *)(v1 + v2 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 5)) )
        *(_BYTE *)(v1 + v2 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 6)) )
        *(_BYTE *)(v1 + v2 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 7)) )
        *(_BYTE *)(v1 + v2 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 8)) )
        *(_BYTE *)(v1 + v2 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 9)) )
        *(_BYTE *)(v1 + v2 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 10)) )
        *(_BYTE *)(v1 + v2 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 11)) )
        *(_BYTE *)(v1 + v2 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 12)) )
        *(_BYTE *)(v1 + v2 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 13)) )
        *(_BYTE *)(v1 + v2 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 14)) )
        *(_BYTE *)(v1 + v2 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v1 + v2 + 15)) )
        *(_BYTE *)(v1 + v2 + 15) = 0x80;
      v2 += 80;
    }
    while ( v3 != v2 );
  }
  *(_DWORD *)(a1 + 772) = 0;
  if ( *(_DWORD *)(a1 + 784) != 0 )
  {
    v4 = *(_QWORD *)(a1 + 792);
    v5 = 0;
    v6 = 80LL * *(unsigned int *)(a1 + 784);
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5)) )
        *(_BYTE *)(v4 + v5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 1)) )
        *(_BYTE *)(v4 + v5 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 2)) )
        *(_BYTE *)(v4 + v5 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 3)) )
        *(_BYTE *)(v4 + v5 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 4)) )
        *(_BYTE *)(v4 + v5 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 5)) )
        *(_BYTE *)(v4 + v5 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 6)) )
        *(_BYTE *)(v4 + v5 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 7)) )
        *(_BYTE *)(v4 + v5 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 8)) )
        *(_BYTE *)(v4 + v5 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 9)) )
        *(_BYTE *)(v4 + v5 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 10)) )
        *(_BYTE *)(v4 + v5 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 11)) )
        *(_BYTE *)(v4 + v5 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 12)) )
        *(_BYTE *)(v4 + v5 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 13)) )
        *(_BYTE *)(v4 + v5 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 14)) )
        *(_BYTE *)(v4 + v5 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v4 + v5 + 15)) )
        *(_BYTE *)(v4 + v5 + 15) = 0x80;
      v5 += 80;
    }
    while ( v6 != v5 );
  }
  *(_DWORD *)(a1 + 788) = 0;
  if ( *(_DWORD *)(a1 + 800) != 0 )
  {
    v7 = *(_QWORD *)(a1 + 816);
    v8 = 0;
    v9 = 144LL * *(unsigned int *)(a1 + 800);
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8)) )
        *(_BYTE *)(v7 + v8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 1)) )
        *(_BYTE *)(v7 + v8 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 2)) )
        *(_BYTE *)(v7 + v8 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 3)) )
        *(_BYTE *)(v7 + v8 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 4)) )
        *(_BYTE *)(v7 + v8 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 5)) )
        *(_BYTE *)(v7 + v8 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 6)) )
        *(_BYTE *)(v7 + v8 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 7)) )
        *(_BYTE *)(v7 + v8 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 8)) )
        *(_BYTE *)(v7 + v8 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 9)) )
        *(_BYTE *)(v7 + v8 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 10)) )
        *(_BYTE *)(v7 + v8 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 11)) )
        *(_BYTE *)(v7 + v8 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 12)) )
        *(_BYTE *)(v7 + v8 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 13)) )
        *(_BYTE *)(v7 + v8 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 14)) )
        *(_BYTE *)(v7 + v8 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v7 + v8 + 15)) )
        *(_BYTE *)(v7 + v8 + 15) = 0x80;
      v8 += 144;
    }
    while ( v9 != v8 );
  }
  *(_DWORD *)(a1 + 804) = 0;
  if ( *(_DWORD *)(a1 + 1984) != 0 )
  {
    v10 = *(_QWORD *)(a1 + 2000);
    v11 = 0;
    v12 = 144LL * *(unsigned int *)(a1 + 1984);
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11)) )
        *(_BYTE *)(v10 + v11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 1)) )
        *(_BYTE *)(v10 + v11 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 2)) )
        *(_BYTE *)(v10 + v11 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 3)) )
        *(_BYTE *)(v10 + v11 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 4)) )
        *(_BYTE *)(v10 + v11 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 5)) )
        *(_BYTE *)(v10 + v11 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 6)) )
        *(_BYTE *)(v10 + v11 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 7)) )
        *(_BYTE *)(v10 + v11 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 8)) )
        *(_BYTE *)(v10 + v11 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 9)) )
        *(_BYTE *)(v10 + v11 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 10)) )
        *(_BYTE *)(v10 + v11 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 11)) )
        *(_BYTE *)(v10 + v11 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 12)) )
        *(_BYTE *)(v10 + v11 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 13)) )
        *(_BYTE *)(v10 + v11 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 14)) )
        *(_BYTE *)(v10 + v11 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v10 + v11 + 15)) )
        *(_BYTE *)(v10 + v11 + 15) = 0x80;
      v11 += 144;
    }
    while ( v12 != v11 );
  }
  *(_DWORD *)(a1 + 1988) = 0;
}

// ===== 1414052f0
__int64 __fastcall sub_1414052F0(__int64 a1)
{
  sub_141509C50(*(unsigned int *)(a1 + 4), *(_QWORD *)(a1 + 8));
  return sub_141405320(a1);
}

// ===== 141914440
char *__fastcall sub_141914440(__int64 a1, __int64 a2)
{
  char *result; // rax
  __int64 v3; // r8
  char *v5; // rdi
  __int64 v6; // rcx
  unsigned __int64 v7; // r9
  unsigned __int64 v8; // r9
  __int64 v9; // r10
  char *v10; // rbx

  result = *(char **)(a1 + 336);
  v3 = *(unsigned int *)(a1 + 332);
  v5 = result;
  if ( *(_DWORD *)(a1 + 332) != 0 )
  {
    v6 = 8 * v3;
    v7 = 0;
    while ( *(_QWORD *)&result[v7] != a2 )
    {
      v7 += 8LL;
      if ( v6 == v7 )
        return result;
    }
    v5 = &result[v7];
    if ( 8 * v3 - 8 != v7 )
    {
      v8 = v7 + 8;
      do
      {
        v9 = *(_QWORD *)&result[v8];
        if ( v9 != a2 )
        {
          *(_QWORD *)v5 = v9;
          v5 += 8;
        }
        v8 += 8LL;
      }
      while ( v6 != v8 );
    }
  }
  v10 = &result[8 * v3];
  if ( v5 != v10 )
  {
    result = (char *)memmove(v5, v10, *(_QWORD *)(a1 + 336) + 8 * v3 - (_QWORD)v10);
    *(_DWORD *)(a1 + 332) -= (unsigned __int64)(v10 - v5) >> 3;
  }
  return result;
}

// ===== 141914310
__int64 __fastcall sub_141914310(__int64 a1, __int64 a2)
{
  __int64 result; // rax
  _QWORD *v4; // rdi
  unsigned int v5; // r14d
  __int64 v6; // rbx
  __int64 v7; // r14
  _QWORD *v8; // rax
  unsigned __int64 v9; // rdx
  void *v10; // rcx

  LODWORD(result) = *(_DWORD *)(a1 + 332);
  if ( (_DWORD)result == *(_DWORD *)(a1 + 328) )
  {
    v5 = 1;
    v6 = a2;
    if ( (unsigned int)result >= 2 )
      v5 = (unsigned int)result >> 1;
    v7 = (unsigned int)result + v5;
    v8 = (_QWORD *)sub_144D9C140(8, 8 * v7);
    v4 = v8;
    if ( *(_DWORD *)(a1 + 332) != 0 )
      memcpy(v8, *(const void **)(a1 + 336), 8LL * *(unsigned int *)(a1 + 332));
    v10 = *(void **)(a1 + 336);
    if ( v10 != nullptr )
      operator delete(v10, v9);
    *(_QWORD *)(a1 + 336) = v4;
    *(_DWORD *)(a1 + 328) = v7;
    a2 = v6;
    LODWORD(result) = *(_DWORD *)(a1 + 332);
  }
  else
  {
    v4 = *(_QWORD **)(a1 + 336);
  }
  result = (unsigned int)result;
  *(_DWORD *)(a1 + 332) = result + 1;
  v4[(unsigned int)result] = a2;
  return result;
}

// ===== 141914140
__int64 __fastcall sub_141914140(__int64 a1, __int16 a2, unsigned __int8 a3)
{
  __int64 result; // rax
  __int64 v7; // rsi
  __int64 v8; // rcx
  __int64 v9; // rbx
  _WORD v10[18]; // [rsp+24h] [rbp-24h] BYREF

  result = sub_1419141F0(*(unsigned int *)(a1 + 24));
  if ( result != 0 )
  {
    v7 = *(_QWORD *)(a1 + 40);
    *(_QWORD *)(a1 + 40) = 0;
    v10[0] = a2;
    v10[1] = a3;
    result = (*(__int64 (__fastcall **)(__int64, _WORD *))(*(_QWORD *)result + 32LL))(result, v10);
    v8 = *(_QWORD *)(a1 + 40);
    if ( v8 != 0 )
    {
      v9 = result;
      (*(void (__fastcall **)(__int64, __int64))(*(_QWORD *)v8 + 24LL))(v8, 1);
      result = v9;
    }
    *(_QWORD *)(a1 + 40) = result;
    if ( v7 != 0 && result != 0 )
    {
      sub_1419141E0(result, v7);
      return (*(__int64 (__fastcall **)(__int64, __int64))(*(_QWORD *)v7 + 24LL))(v7, 1);
    }
    if ( v7 != 0 )
      return (*(__int64 (__fastcall **)(__int64, __int64))(*(_QWORD *)v7 + 24LL))(v7, 1);
  }
  return result;
}

// ===== 1420b6170
__int64 sub_1420B6170()
{
  void *v0; // rsp
  void *v1; // rsp
  __int64 v2; // rsi
  unsigned int v3; // ecx
  const void *v4; // rdx
  size_t v5; // r8
  __int64 result; // rax
  __int64 v7; // r14
  __int64 v8; // rax
  bool v9; // cc
  __int64 v10; // r14
  void *v11; // rdi
  __int64 v12; // [rsp+0h] [rbp-20h] BYREF
  unsigned int v13; // [rsp+8h] [rbp-18h]
  int v14; // [rsp+Ch] [rbp-14h]
  __int64 *v15; // [rsp+10h] [rbp-10h] BYREF
  unsigned int v16; // [rsp+18h] [rbp-8h]
  int v17; // [rsp+1Ch] [rbp-4h]

  v0 = alloca((4 * ((unsigned __int16)dword_14AB77BD4 >> 5) + 19) & 0x3FF0);
  v12 = (__int64)&v12;
  v14 = dword_14AB77BD4;
  v13 = (unsigned int)(dword_14AB77BD4 + 31) >> 5;
  if ( dword_14AB77BD4 != 0 )
    memset(&v12, 0, 4 * ((unsigned int)(dword_14AB77BD4 + 31) >> 5));
  v1 = alloca((4 * ((unsigned __int16)dword_14AB77C5C >> 5) + 19) & 0x3FF0);
  v15 = &v12;
  v17 = dword_14AB77C5C;
  v16 = (unsigned int)(dword_14AB77C5C + 31) >> 5;
  if ( dword_14AB77C5C != 0 )
    memset(&v12, 0, 4 * ((unsigned int)(dword_14AB77C5C + 31) >> 5));
  v2 = (unsigned int)dword_14AB787F4;
  if ( dword_14AB787F4 != 0 )
  {
    v3 = dword_14AB78804;
    v4 = qword_14AB787F8;
    v5 = 8LL * (unsigned int)dword_14AB787F4;
    if ( dword_14AB78804 + dword_14AB787F4 > (unsigned int)dword_14AB78800 )
    {
      v11 = qword_14AB787F8;
      sub_145761EB0(&dword_14AB78800, (unsigned int)(dword_14AB78804 + dword_14AB787F4));
      v5 = 8 * v2;
      v4 = v11;
      v3 = dword_14AB78804;
    }
    memcpy((char *)qword_14AB78808 + 8 * v3, v4, v5);
    dword_14AB78804 += v2;
  }
  dword_14AB787F4 = 0;
  result = (unsigned int)(dword_14AB7A01C - 1);
  if ( dword_14AB7A01C - 1 >= 0 )
  {
    v7 = (unsigned int)result + 1LL;
    do
    {
      v8 = *((unsigned __int16 *)&unk_14AB778D0
           + 48 * (unsigned int)*((unsigned __int8 *)&unk_14AB778D0 + 2 * v7 + 10063)
           + 1956);
      if ( v8 != 0xFFFF )
        sub_1401D63C0(qword_14AB7A0A8 + 152 * v8, &v12, &v15);
      v9 = v7-- <= 1;
    }
    while ( !v9 );
    result = (unsigned int)(dword_14AB7A01C - 1);
    if ( dword_14AB7A01C - 1 >= 0 )
    {
      v10 = (unsigned int)result + 1LL;
      do
      {
        result = *((unsigned __int16 *)&unk_14AB778D0
                 + 48 * (unsigned int)*((unsigned __int8 *)&unk_14AB778D0 + 2 * v10 + 10063)
                 + 1964);
        if ( result != 0xFFFF )
          result = sub_1401D63C0(qword_14AB7A0A8 + 152 * result, &v12, &v15);
        v9 = v10-- <= 1;
      }
      while ( !v9 );
    }
  }
  return result;
}

// ===== 141509b80
__int64 __fastcall sub_141509B80(__int64 a1)
{
  __int64 result; // rax
  __int64 v3; // rdi
  __int64 v4; // rbx

  sub_141509C10(*(unsigned int *)(a1 + 68), *(_QWORD *)(a1 + 72));
  sub_144DB8710(a1);
  sub_141509C90(*(unsigned int *)(a1 + 752), *(_QWORD *)(a1 + 760));
  result = *(unsigned int *)(a1 + 3204);
  if ( *(_DWORD *)(a1 + 3204) != 0 )
  {
    v3 = a1 + 3208;
    v4 = 96 * result;
    do
    {
      result = sub_141509BF0(v3);
      v3 += 96;
      v4 -= 96;
    }
    while ( v4 != 0 );
  }
  *(_BYTE *)(a1 + 10119) = 0;
  return result;
}
