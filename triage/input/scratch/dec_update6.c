
// ===== 1401d69d0
__int64 __fastcall sub_1401D69D0(__int64 a1, unsigned __int64 a2, __int64 a3)
{
  __int64 result; // rax
  _QWORD *v4; // rsi
  __int64 v5; // rbx
  unsigned int v6; // r14d
  __int64 v7; // rdi
  unsigned __int64 v8; // r15
  __int64 v9; // r14
  _QWORD *v10; // rax
  void *v11; // rcx

  LODWORD(result) = *(_DWORD *)(a2 + 4);
  if ( (_DWORD)result == *(_DWORD *)a2 )
  {
    v5 = a3;
    v6 = 1;
    v7 = a1;
    v8 = a2;
    if ( (unsigned int)result >= 2 )
      v6 = (unsigned int)result >> 1;
    v9 = (unsigned int)result + v6;
    v10 = (_QWORD *)sub_144D9C140(8, 8 * v9);
    a2 = v8;
    v4 = v10;
    if ( *(_DWORD *)(v8 + 4) != 0 )
    {
      memcpy(v10, *(const void **)(v8 + 8), 8LL * *(unsigned int *)(v8 + 4));
      a2 = v8;
    }
    v11 = *(void **)(a2 + 8);
    if ( v11 != nullptr )
    {
      operator delete(v11, a2);
      a2 = v8;
    }
    *(_QWORD *)(a2 + 8) = v4;
    *(_DWORD *)a2 = v9;
    a3 = v5;
    a1 = v7;
    LODWORD(result) = *(_DWORD *)(a2 + 4);
  }
  else
  {
    v4 = *(_QWORD **)(a2 + 8);
  }
  result = (unsigned int)result;
  *(_DWORD *)(a2 + 4) = result + 1;
  v4[(unsigned int)result] = a3;
  if ( *(_DWORD *)(a3 + 28) != 3 && (*(_BYTE *)(a1 + 108) & 2) != 0 )
  {
    LOBYTE(a2) = 1;
    return sub_1414F3840(a3, a2);
  }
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

// ===== 1411fc2f0
__int64 __fastcall sub_1411FC2F0(__int64 a1)
{
  sub_1411FC320(*(unsigned int *)(a1 + 4), *(_QWORD *)(a1 + 8));
  return sub_1411FC320(*(unsigned int *)(a1 + 20), *(_QWORD *)(a1 + 24));
}

// ===== 1411fc1e0
__int64 sub_1411FC1E0()
{
  __int64 v0; // rdi
  unsigned int v1; // esi
  unsigned int v2; // ebp
  __int64 v3; // rbx
  __int64 v4; // rcx
  __int64 result; // rax
  __int64 v6; // rbx
  __int64 v7; // r14
  __int64 v8; // rcx

  v0 = qword_14AB77E88;
  v1 = 16 * dword_14AB77E80;
  if ( 16 * dword_14AB77E80 != 0 )
  {
    v2 = 0;
    while ( __OFSUB__(0, *(_BYTE *)((v2 & 0xF) + qword_14AB77E88 + 1936LL * (v2 >> 4))) )
    {
      if ( v1 == ++v2 )
      {
        v2 = 16 * dword_14AB77E80;
        break;
      }
    }
  }
  else
  {
    v2 = 0;
  }
  v3 = 1936LL * (dword_14AB77E80 & 0xFFFFFFF);
  v4 = 120 * (v2 & 0xF);
  result = 1936LL * (v2 >> 4);
  if ( result + v4 == v3 )
    return result;
  v6 = v3 + 16;
  v7 = qword_14AB77E88 + 8;
  v8 = result + v4 + 16;
  do
  {
    sub_1411FC2F0(v7 + v8);
    result = v1;
    if ( v2 != v1 )
    {
      for ( result = v2 + 1; (unsigned int)result < v1; result = (unsigned int)(result + 1) )
      {
        if ( !__OFSUB__(0, *(_BYTE *)((result & 0xF) + v0 + 1936LL * ((unsigned int)result >> 4))) )
          goto LABEL_11;
LABEL_10:
        ;
      }
      if ( (_DWORD)result != v1 )
        goto LABEL_10;
      result = v1;
    }
LABEL_11:
    v2 = result;
    v8 = 1936LL * ((unsigned int)result >> 4) + 120 * (unsigned int)(result & 0xF) + 16;
  }
  while ( v8 != v6 );
  return result;
}

// ===== 1401d6ab0
bool __fastcall sub_1401D6AB0(__int64 a1, __int64 a2)
{
  int v4; // eax
  __int64 v5; // rdx
  _QWORD *ThreadLocalStoragePointer; // rcx
  unsigned __int64 v7; // r15
  unsigned __int64 v8; // r12
  unsigned int v9; // ebp
  __int64 v10; // r14
  __int64 v11; // r13
  __int64 v12; // rsi
  __int64 v13; // rax
  _QWORD *v14; // rdx
  __int64 v15; // rcx
  __int64 v16; // rax
  unsigned int v17; // ecx
  int v18; // eax
  int v19; // edx
  __int64 v21; // r14
  int v22; // [rsp+24h] [rbp-44h]

  v4 = sub_1401D6760(*(unsigned int *)(a1 + 304), *(unsigned int *)(a1 + 308));
  if ( v4 < 0 )
    return false;
  v22 = v4;
  ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
  if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
    sub_1455DB994(ThreadLocalStoragePointer, v5);
  v7 = *(_QWORD *)(a1 + 320);
  v8 = HIDWORD(v7);
  if ( *(_DWORD *)(a2 + 4) != 0 )
  {
    v9 = dword_14AB77E80;
    v10 = qword_14AB77E88;
    v11 = 4LL * *(unsigned int *)(a2 + 4);
    v12 = 0;
    do
    {
      v13 = sub_1401D6BF0(v9, v10, *(unsigned int *)(a2 + v12 + 8));
      if ( v13 != 0 )
      {
        v14 = NtCurrentTeb()->ThreadLocalStoragePointer;
        v15 = v14[TlsIndex];
        if ( *(_BYTE *)(v15 + 8) == 0 )
        {
          v21 = v13;
          sub_1455DB994(v15, v14);
          v13 = v21;
          v9 = dword_14AB77E80;
          v10 = qword_14AB77E88;
        }
        v16 = *(_QWORD *)(v13 + 100);
        LODWORD(v7) = v16 | v7;
        LODWORD(v8) = HIDWORD(v16) | v8;
      }
      v12 += 4;
    }
    while ( v11 != v12 );
  }
  v17 = v8 & ~*(_DWORD *)(a1 + 316);
  v18 = 63;
  if ( v17 != 0 || (v19 = -1, v17 = v7 & ~*(_DWORD *)(a1 + 312), v18 = 31, v17 != 0) )
    v19 = v18 - __lzcnt(v17);
  return v22 >= v19;
}
