
// ===== 1441c9910
__int64 __fastcall sub_1441C9910(unsigned int a1)
{
  __int64 result; // rax
  unsigned __int64 ThreadLocalStoragePointer; // rdx
  _BYTE *v4; // rcx
  __int64 v5; // rdi
  __int64 v6; // rdx
  _QWORD *v7; // rcx
  __int64 v8; // rdx
  _QWORD *v9; // rcx
  int v10; // eax
  __int64 v11; // rcx
  unsigned int v12; // eax
  __int64 v13; // rdx
  _QWORD *v14; // rcx
  unsigned __int16 v15; // ax
  __int64 v16; // rcx
  __int16 v17; // dx

  result = sub_1401D6BF0((unsigned int)dword_14AB77E80, qword_14AB77E88, a1 >> 8);
  if ( result != 0 && *(float *)(result + 52) != 0.0 )
  {
    ThreadLocalStoragePointer = (unsigned __int64)NtCurrentTeb()->ThreadLocalStoragePointer;
    v4 = *(_BYTE **)(ThreadLocalStoragePointer + 8LL * (unsigned int)TlsIndex);
    LOBYTE(v4) = v4[8];
    if ( (_BYTE)v4 == 0 )
    {
      v5 = result;
      sub_1455DB994(v4, ThreadLocalStoragePointer);
      ThreadLocalStoragePointer = (unsigned __int64)NtCurrentTeb()->ThreadLocalStoragePointer;
      result = v5;
      v4 = *(_BYTE **)(ThreadLocalStoragePointer + 8LL * (unsigned int)TlsIndex);
      LOBYTE(v4) = v4[8];
    }
    if ( (*(_BYTE *)(result + 108) & 1) != 0 )
    {
      if ( (_BYTE)v4 == 0 )
      {
        sub_1455DB994(v4, ThreadLocalStoragePointer);
        v7 = NtCurrentTeb()->ThreadLocalStoragePointer;
        if ( *(_BYTE *)(v7[TlsIndex] + 8LL) == 0 )
        {
          sub_1455DB994(v7, v6);
          v9 = NtCurrentTeb()->ThreadLocalStoragePointer;
          if ( *(_BYTE *)(v9[TlsIndex] + 8LL) == 0 )
            sub_1455DB994(v9, v8);
        }
      }
      v10 = (unsigned __int16)word_14AB7A248;
      if ( word_14AB7A248 == word_14AB7A24A )
      {
        sub_1441C9600(&qword_14AB7A240, (unsigned int)(unsigned __int16)word_14AB7A248 + 16);
        v10 = (unsigned __int16)word_14AB7A248;
      }
      v11 = qword_14AB7A240;
      ThreadLocalStoragePointer = (unsigned int)(v10 + 1);
      v12 = 16 * (unsigned __int16)v10;
      word_14AB7A248 = ThreadLocalStoragePointer;
      *(_DWORD *)(qword_14AB7A240 + v12) = a1;
      *(_QWORD *)(v11 + v12 + 4) = 49;
      *(_DWORD *)(v11 + v12 + 12) = 0;
      v4 = NtCurrentTeb()->ThreadLocalStoragePointer;
      LOBYTE(v4) = *(_BYTE *)(*(_QWORD *)&v4[8 * TlsIndex] + 8LL);
    }
    if ( (_BYTE)v4 == 0 )
    {
      sub_1455DB994(v4, ThreadLocalStoragePointer);
      v14 = NtCurrentTeb()->ThreadLocalStoragePointer;
      if ( *(_BYTE *)(v14[TlsIndex] + 8LL) == 0 )
        sub_1455DB994(v14, v13);
    }
    v15 = word_14AB7A248;
    if ( word_14AB7A248 == word_14AB7A24A )
    {
      sub_1441C9600(&qword_14AB7A240, (unsigned int)(unsigned __int16)word_14AB7A248 + 16);
      v15 = word_14AB7A248;
    }
    v16 = qword_14AB7A240;
    v17 = v15 + 1;
    result = 16 * (unsigned int)v15;
    word_14AB7A248 = v17;
    *(_DWORD *)(qword_14AB7A240 + (unsigned int)result) = a1;
    *(_QWORD *)(v16 + (unsigned int)result + 4) = 17;
    *(_DWORD *)(v16 + (unsigned int)result + 12) = 0;
  }
  return result;
}

// ===== 1454cf590
__int64 __fastcall sub_1454CF590(unsigned int a1)
{
  __int64 result; // rax
  __int64 v3; // r13
  unsigned int v4; // r14d
  unsigned int v5; // ebx
  unsigned int *v6; // rdi
  __int64 v7; // rcx
  __int64 v8; // r8
  __int64 v9; // rdx
  __int64 v10; // r15
  __int64 v11; // rcx
  __int64 v12; // r12
  _BYTE *v13; // rcx
  unsigned int i; // eax
  __int64 v15; // rdx
  __int64 v16; // r12
  unsigned int v17; // [rsp+28h] [rbp-F0h]
  unsigned int v18; // [rsp+2Ch] [rbp-ECh] BYREF
  __int64 v19; // [rsp+30h] [rbp-E8h]
  __int64 v20; // [rsp+38h] [rbp-E0h] BYREF
  unsigned int v21; // [rsp+44h] [rbp-D4h]
  _QWORD v22[25]; // [rsp+50h] [rbp-C8h] BYREF

  result = dword_14AB77EB0[296 * (dword_14AB7A314 & 1)];
  v3 = *(_QWORD *)&dword_14AB77EB0[296 * (dword_14AB7A314 & 1) + 4];
  v4 = 16 * dword_14AB77EB0[296 * (dword_14AB7A314 & 1)];
  if ( v4 != 0 )
  {
    v5 = 0;
    while ( __OFSUB__(0, *(_BYTE *)((v5 & 0xF) + v3 + 144LL * (v5 >> 4))) )
    {
      if ( v4 == ++v5 )
      {
        v5 = 16 * dword_14AB77EB0[296 * (dword_14AB7A314 & 1)];
        break;
      }
    }
  }
  else
  {
    v5 = 0;
  }
  v6 = (unsigned int *)((char *)&unk_14AB778D0 + 1184 * (dword_14AB7A314 & 1) + 1504);
  v7 = (unsigned int)(16 * result);
  v8 = v5 & 0xF;
  v9 = 144LL * (v5 >> 4);
  if ( v9 + 8 * v8 != 9 * v7 )
  {
    v10 = 9 * v7 + 16;
    v11 = v9 + 8 * v8 + 16;
    do
    {
      v12 = *(_QWORD *)(v3 + v11);
      if ( *(_BYTE *)(v12 + 65) == 1 && *(_DWORD *)(v12 + 32) != a1 )
      {
        v13 = *(_BYTE **)(v12 + 8);
        if ( v13[8] != 0 || (*(unsigned __int8 (__fastcall **)(_BYTE *))(*(_QWORD *)v13 + 40LL))(v13) != 0 )
        {
          v22[0] = 32;
          sub_1452467C0(*(unsigned int *)(*(_QWORD *)(v12 + 16) + 4LL), *(_QWORD *)(*(_QWORD *)(v12 + 16) + 8LL), v22);
          if ( HIDWORD(v22[0]) != 0 )
          {
            v16 = 0;
            v19 = 4LL * HIDWORD(v22[0]);
            do
            {
              v18 = *(_DWORD *)((char *)&v22[1] + v16);
              v17 = v18;
              sub_145091FF0(&dword_14AB77E80, &v20, &v18);
              sub_140EEAE10(v17, 120LL * (v21 & 0xF) + v20 + 1936LL * (v21 >> 4) + 24, a1);
              v16 += 4;
            }
            while ( v19 != v16 );
          }
        }
        else
        {
          sub_140EE8A40(v12, a1, 0);
          sub_140EE8B40(v12);
        }
      }
      i = v4;
      if ( v5 != v4 )
      {
        for ( i = v5 + 1; ; ++i )
        {
          if ( i >= v4 )
          {
            if ( i == v4 )
            {
              i = v4;
              break;
            }
          }
          else if ( !__OFSUB__(0, *(_BYTE *)((i & 0xF) + v3 + 144LL * (i >> 4))) )
          {
            break;
          }
        }
      }
      v5 = i;
      v11 = 144LL * (i >> 4) + 8LL * (i & 0xF) + 16;
    }
    while ( v11 != v10 );
    v3 = *((_QWORD *)v6 + 2);
    result = *v6;
  }
  if ( (_DWORD)result != 0 )
  {
    v15 = 0;
    result = 144LL * (unsigned int)result;
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15)) )
        *(_BYTE *)(v3 + v15) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 1)) )
        *(_BYTE *)(v3 + v15 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 2)) )
        *(_BYTE *)(v3 + v15 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 3)) )
        *(_BYTE *)(v3 + v15 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 4)) )
        *(_BYTE *)(v3 + v15 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 5)) )
        *(_BYTE *)(v3 + v15 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 6)) )
        *(_BYTE *)(v3 + v15 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 7)) )
        *(_BYTE *)(v3 + v15 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 8)) )
        *(_BYTE *)(v3 + v15 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 9)) )
        *(_BYTE *)(v3 + v15 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 10)) )
        *(_BYTE *)(v3 + v15 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 11)) )
        *(_BYTE *)(v3 + v15 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 12)) )
        *(_BYTE *)(v3 + v15 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 13)) )
        *(_BYTE *)(v3 + v15 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 14)) )
        *(_BYTE *)(v3 + v15 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v15 + 15)) )
        *(_BYTE *)(v3 + v15 + 15) = 0x80;
      v15 += 144;
    }
    while ( result != v15 );
  }
  v6[1] = 0;
  return result;
}

// ===== 1455ca660
void __fastcall sub_1455CA660()
{
  __int128 v0; // xmm6
  __int128 v1; // xmm7
  __int128 v2; // xmm8
  __int64 v3; // rdi
  unsigned int v4; // esi
  unsigned int v5; // ebp
  __int64 v6; // rbx
  __int64 v7; // rcx
  __int64 v8; // rax
  __int64 v9; // rdx
  __int64 v10; // rbx
  __int64 v11; // r15
  unsigned int i; // eax
  _QWORD *ThreadLocalStoragePointer; // rcx
  int v14; // [rsp+2Ch] [rbp-6Ch] BYREF
  __int128 v15; // [rsp+30h] [rbp-68h]
  __int128 v16; // [rsp+40h] [rbp-58h]
  __int128 v17; // [rsp+50h] [rbp-48h]

  v17 = v2;
  v16 = v1;
  v15 = v0;
  if ( dword_14AB77C98 > 0 )
  {
    v3 = qword_14AB77E88;
    v4 = 16 * dword_14AB77E80;
    if ( 16 * dword_14AB77E80 != 0 )
    {
      v5 = 0;
      while ( __OFSUB__(0, *(_BYTE *)((v5 & 0xF) + qword_14AB77E88 + 1936LL * (v5 >> 4))) )
      {
        if ( v4 == ++v5 )
        {
          v5 = 16 * dword_14AB77E80;
          break;
        }
      }
    }
    else
    {
      v5 = 0;
    }
    v6 = 1936LL * (dword_14AB77E80 & 0xFFFFFFF);
    v7 = 120 * (v5 & 0xF);
    v8 = 1936LL * (v5 >> 4);
    v9 = v8 + v7;
    if ( v8 + v7 != v6 )
    {
      v10 = v6 + 16;
      v11 = v8 + v7 + 16;
      do
      {
        if ( *(float *)(v3 + v11 + 60) != 0.0 )
        {
          ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
          if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
            sub_1455DB994(ThreadLocalStoragePointer, v9);
          v14 = *(_DWORD *)(v3 + v11 + 52);
          sub_1441CBDA0(qword_14AB77C88, *(_DWORD *)(v3 + v11 + 48), &v14);
        }
        i = v4;
        if ( v5 != v4 )
        {
          for ( i = v5 + 1; ; ++i )
          {
            if ( i >= v4 )
            {
              if ( i == v4 )
              {
                i = v4;
                break;
              }
            }
            else if ( !__OFSUB__(0, *(_BYTE *)((i & 0xF) + v3 + 1936LL * (i >> 4))) )
            {
              break;
            }
          }
        }
        v5 = i;
        v9 = 120 * (i & 0xF);
        v11 = 1936LL * (i >> 4) + v9 + 16;
      }
      while ( v11 != v10 );
    }
  }
}

// ===== 1455ca7f0
__int64 sub_1455CA7F0()
{
  __int64 v0; // rdx
  __int64 result; // rax
  __int64 v2; // r8
  __int64 v3; // rcx
  __int64 v4; // r9

  v0 = 16 * (dword_14AB7A314 & 1u);
  result = v0 + 0x14AB77E90LL;
  v2 = *(unsigned int *)((char *)&unk_14AB77E90 + v0);
  if ( *(_DWORD *)((char *)&unk_14AB77E90 + v0) != 0 )
  {
    v3 = *(_QWORD *)((char *)&unk_14AB778D0 + v0 + 1480);
    v4 = 0;
    do
    {
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4)) )
        *(_BYTE *)(v3 + v4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 1)) )
        *(_BYTE *)(v3 + v4 + 1) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 2)) )
        *(_BYTE *)(v3 + v4 + 2) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 3)) )
        *(_BYTE *)(v3 + v4 + 3) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 4)) )
        *(_BYTE *)(v3 + v4 + 4) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 5)) )
        *(_BYTE *)(v3 + v4 + 5) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 6)) )
        *(_BYTE *)(v3 + v4 + 6) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 7)) )
        *(_BYTE *)(v3 + v4 + 7) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 8)) )
        *(_BYTE *)(v3 + v4 + 8) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 9)) )
        *(_BYTE *)(v3 + v4 + 9) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 10)) )
        *(_BYTE *)(v3 + v4 + 10) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 11)) )
        *(_BYTE *)(v3 + v4 + 11) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 12)) )
        *(_BYTE *)(v3 + v4 + 12) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 13)) )
        *(_BYTE *)(v3 + v4 + 13) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 14)) )
        *(_BYTE *)(v3 + v4 + 14) = 0x80;
      if ( !__OFSUB__(0, *(_BYTE *)(v3 + v4 + 15)) )
        *(_BYTE *)(v3 + v4 + 15) = 0x80;
      v4 += 80;
    }
    while ( 80 * v2 != v4 );
  }
  *(_DWORD *)(v0 + 0x14AB77E94LL) = 0;
  return result;
}

// ===== 14544ac20
__int64 sub_14544AC20()
{
  __int64 v0; // r14
  unsigned int v1; // ebx
  unsigned int v2; // ebp
  __int64 result; // rax
  __int64 v4; // rdx
  __int64 v5; // rcx
  __int64 v6; // r15
  __int64 v7; // rdx
  __int64 v8; // r13
  char v9; // si
  __int16 v10; // [rsp+24h] [rbp-44h] BYREF
  char v11; // [rsp+26h] [rbp-42h]
  char v12; // [rsp+27h] [rbp-41h]

  v0 = *(_QWORD *)&dword_14AB77E90[4 * (dword_14AB7A314 & 1) + 2];
  v1 = 16 * dword_14AB77E90[4 * (dword_14AB7A314 & 1)];
  if ( v1 != 0 )
  {
    v2 = 0;
    while ( __OFSUB__(0, *(_BYTE *)((v2 & 0xF) + v0 + 80LL * (v2 >> 4))) )
    {
      if ( v1 == ++v2 )
      {
        v2 = 16 * dword_14AB77E90[4 * (dword_14AB7A314 & 1)];
        break;
      }
    }
  }
  else
  {
    v2 = 0;
  }
  result = (unsigned int)(16 * dword_14AB77E90[4 * (dword_14AB7A314 & 1)]);
  v4 = v2 & 0xF;
  v5 = 80LL * (v2 >> 4);
  if ( v5 + 4 * v4 != 5 * result )
  {
    v6 = 5 * result + 16;
    v7 = v5 + 4 * v4 + 16;
    do
    {
      v8 = *(unsigned __int16 *)(v0 + v7);
      v9 = *(_BYTE *)(v0 + v7 + 2);
      LOBYTE(v7) = dword_14AB7A314;
      if ( (unsigned __int8)sub_140A04AB0(qword_14AB77BD8 + 352 * v8, v7) != 0 )
      {
        v10 = v8;
        v11 = v9;
        v12 = 0;
        sub_145091E40(&unk_14AB77B90, &v10);
      }
      result = v1;
      if ( v2 != v1 )
      {
        for ( result = v2 + 1; ; result = (unsigned int)(result + 1) )
        {
          if ( (unsigned int)result >= v1 )
          {
            if ( (_DWORD)result == v1 )
            {
              result = v1;
              break;
            }
          }
          else if ( !__OFSUB__(0, *(_BYTE *)((result & 0xF) + v0 + 80LL * ((unsigned int)result >> 4))) )
          {
            break;
          }
        }
      }
      v2 = result;
      v7 = 80LL * ((unsigned int)result >> 4) + 4 * (result & 0xF) + 16;
    }
    while ( v7 != v6 );
  }
  return result;
}

// ===== 14074a3b0
void __fastcall sub_14074A3B0(int a1, unsigned __int64 a2)
{
  __int64 v3; // rax
  _QWORD *ThreadLocalStoragePointer; // rcx
  bool v5; // zf
  char *v6; // r14
  __int64 v7; // rbx
  __int64 v8; // r15
  char *v9; // r14
  __int64 v10; // rbx
  __int64 v11; // r15
  int v12; // [rsp+2Ch] [rbp-4Ch] BYREF
  __int64 v13; // [rsp+30h] [rbp-48h]
  _BYTE *v14; // [rsp+38h] [rbp-40h]
  _BYTE v15[56]; // [rsp+40h] [rbp-38h] BYREF

  v14 = v15;
  v13 = 0x800000008LL;
  v15[0] = byte_14AB7A0E8;
  v15[1] = byte_14AB7A118;
  v15[2] = byte_14AB7A148;
  v15[3] = byte_14AB7A178;
  LOBYTE(a2) = byte_14AB7A1D8;
  v15[4] = byte_14AB7A1A8;
  v15[5] = byte_14AB7A1D8;
  v15[6] = byte_14AB7A208;
  ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
  v3 = ThreadLocalStoragePointer[TlsIndex];
  LOBYTE(ThreadLocalStoragePointer) = byte_14AB7A238;
  v5 = *(_BYTE *)(v3 + 8) == 0;
  v15[7] = byte_14AB7A238;
  if ( v5 )
    sub_1455DB994(ThreadLocalStoragePointer, a2);
  if ( *(_QWORD *)(*(_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + 5192LL) == 0 )
    v12 = 0;
  if ( dword_14AB78804 != 0 )
  {
    v9 = (char *)qword_14AB78808;
    v10 = 8LL * (unsigned int)dword_14AB78804;
    v11 = 0;
    do
    {
      sub_14074A530(*(_QWORD *)&v9[v11], HIDWORD(v13), (_DWORD)v14, a1, (__int64)&v12);
      v11 += 8;
    }
    while ( v10 != v11 );
  }
  dword_14AB78804 = 0;
  if ( dword_14AB787F4 != 0 )
  {
    v6 = (char *)qword_14AB787F8;
    v7 = 8LL * (unsigned int)dword_14AB787F4;
    v8 = 0;
    do
    {
      sub_14074A530(*(_QWORD *)&v6[v8], HIDWORD(v13), (_DWORD)v14, a1, (__int64)&v12);
      v8 += 8;
    }
    while ( v7 != v8 );
  }
  HIDWORD(v13) = 0;
  if ( v15 != v14 && v14 != nullptr )
    operator delete(v14, a2);
}

// ===== 1420b6380
// attributes: thunk
unsigned __int64 sub_1420B6380()
{
  return sub_144E4BA80();
}
