
// ===== 141405270
void sub_141405270()
{
  __int64 v0; // rsi
  __int64 v1; // rdi

  if ( byte_14AB7A318 == 1 && (unsigned __int8)sub_141BA5240(&unk_14AB77B90) == 0 )
  {
    sub_141406240((unsigned int)dword_14AB77E80, qword_14AB77E88);
    if ( dword_14AB77BD4 != 0 )
    {
      v0 = qword_14AB77BD8;
      v1 = 352LL * (unsigned int)dword_14AB77BD4;
      do
      {
        sub_1414052F0(v0);
        v0 += 352;
        v1 -= 352;
      }
      while ( v1 != 0 );
    }
    *(_WORD *)((char *)&dword_14AB7A314 + 3) = 1;
  }
}

// ===== 141913ee0
void __fastcall sub_141913EE0()
{
  unsigned int v0; // ebp
  __int64 v1; // rsi
  unsigned __int64 v2; // rdx
  unsigned int v3; // r15d
  __int64 v4; // r12
  __int64 v5; // rax
  __int64 v6; // r14
  __int64 v7; // rbx
  __int64 v8; // r13
  __int64 v9; // r15
  __int64 v10; // rax
  __int64 v11; // r14
  __int64 v12; // rbx
  __int64 v13; // r12
  unsigned __int16 v14; // [rsp+20h] [rbp-68h] BYREF
  char v15; // [rsp+22h] [rbp-66h]
  unsigned __int16 v16; // [rsp+24h] [rbp-64h] BYREF
  char v17; // [rsp+26h] [rbp-62h]
  __int64 v18; // [rsp+28h] [rbp-60h]
  int v19; // [rsp+30h] [rbp-58h]
  int v20; // [rsp+34h] [rbp-54h]
  _BYTE *v21; // [rsp+38h] [rbp-50h]
  _BYTE v22[72]; // [rsp+40h] [rbp-48h] BYREF

  if ( byte_14AB7A319 != 0 )
  {
    v1 = qword_14AB77C60;
    v21 = v22;
    v19 = 8;
    v22[0] = byte_14AB7A0E8;
    v22[1] = byte_14AB7A118;
    v22[2] = byte_14AB7A148;
    v22[3] = byte_14AB7A178;
    v22[4] = byte_14AB7A1A8;
    v22[5] = byte_14AB7A1D8;
    v22[6] = byte_14AB7A208;
    v20 = 8;
    dword_14AB787F4 = 0;
    dword_14AB78804 = 0;
    v22[7] = byte_14AB7A238;
    if ( dword_14AB77C5C != 0 )
    {
      v18 = qword_14AB77C60 + 48LL * (unsigned int)dword_14AB77C5C;
      do
      {
        sub_140D1B0B0(&unk_14AB77B90, &v16, *(unsigned int *)(v1 + 24));
        LOBYTE(v0) = v17;
        if ( v17 != 0 )
        {
          v3 = v16;
          if ( v16 != 0 )
          {
            v4 = *(_QWORD *)(v1 + 40);
            if ( v4 != 0 )
            {
              v5 = (*(__int64 (__fastcall **)(_QWORD))(*(_QWORD *)v4 + 56LL))(*(_QWORD *)(v1 + 40));
              if ( *(_DWORD *)(v5 + 4) != 0 )
              {
                v6 = *(_QWORD *)(v5 + 8);
                v7 = 4LL * *(unsigned int *)(v5 + 4);
                v8 = 0;
                do
                {
                  sub_140B1B050((__int64)&unk_14AB77B90, (__int64)&v14, *(_DWORD *)(v6 + v8));
                  if ( v15 != 0 && v14 != 0 )
                    sub_141914440(qword_14AB77BD8 + 352LL * v14, v4);
                  v8 += 4;
                }
                while ( v7 != v8 );
              }
            }
            sub_141914140(v1, v3, v0);
            v9 = *(_QWORD *)(v1 + 40);
            if ( v9 != 0 )
            {
              v10 = (*(__int64 (__fastcall **)(_QWORD))(*(_QWORD *)v9 + 56LL))(*(_QWORD *)(v1 + 40));
              if ( *(_DWORD *)(v10 + 4) != 0 )
              {
                v11 = *(_QWORD *)(v10 + 8);
                v12 = 4LL * *(unsigned int *)(v10 + 4);
                v13 = 0;
                do
                {
                  sub_140B1B050((__int64)&unk_14AB77B90, (__int64)&v14, *(_DWORD *)(v11 + v13));
                  if ( v15 != 0 && v14 != 0 )
                    sub_141914310(qword_14AB77BD8 + 352LL * v14, v9);
                  v13 += 4;
                }
                while ( v12 != v13 );
              }
            }
            else if ( *(_DWORD *)(v1 + 28) != 0 )
            {
              *(_DWORD *)(v1 + 28) = 1;
            }
          }
        }
        v1 += 48;
      }
      while ( v1 != v18 );
      byte_14AB7A319 = 0;
      HIBYTE(dword_14AB7A314) = 1;
      v20 = 0;
      if ( v22 != v21 && v21 != nullptr )
        operator delete(v21, v2);
    }
    else
    {
      byte_14AB7A319 = 0;
      HIBYTE(dword_14AB7A314) = 1;
    }
  }
}

// ===== 1441cb330
__int64 sub_1441CB330()
{
  __int64 v0; // rdx
  _QWORD *ThreadLocalStoragePointer; // rcx
  __int64 *v2; // rax
  __int64 v3; // rcx
  __int64 v4; // rax
  __int64 v5; // rdx
  __int64 *v6; // rsi
  __int64 v7; // rdx
  bool v8; // al
  _QWORD *v9; // rcx
  unsigned __int64 v10; // rsi
  __int64 v11; // rdx
  _QWORD *v12; // rcx
  __int64 v13; // rax
  unsigned __int64 v15; // [rsp+20h] [rbp-28h] BYREF
  unsigned __int64 v16; // [rsp+28h] [rbp-20h] BYREF
  __int64 v17; // [rsp+30h] [rbp-18h] BYREF
  __int64 v18; // [rsp+38h] [rbp-10h] BYREF

  sub_140004B40((__int64)&unk_14AB77B98);
  if ( HIBYTE(dword_14AB7A314) == 1 )
    sub_141509B80(&unk_14AB77B90);
  ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
  if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
    sub_1455DB994(ThreadLocalStoragePointer, v0);
  v2 = (__int64 *)NtCurrentTeb()->ThreadLocalStoragePointer;
  v3 = *v2;
  v4 = *(_QWORD *)(*v2 + 5192);
  if ( v4 == 0 )
    v17 = 0;
  v5 = *((_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + (unsigned int)TlsIndex);
  if ( *(_BYTE *)(v5 + 8) == 0 )
  {
    v6 = (__int64 *)(v3 + 5192);
    sub_1455DB994(v3, v5);
    v4 = *v6;
  }
  if ( v4 == 0 )
    v15 = 0;
  sub_1450EA3C0(&v17, &v15);
  if ( v15 != 0 )
  {
    v9 = NtCurrentTeb()->ThreadLocalStoragePointer;
    if ( *(_BYTE *)(v9[TlsIndex] + 8LL) != 0 )
    {
      v10 = v15;
      v16 = v15;
    }
    else
    {
      sub_1455DB994(v9, v7);
      v12 = NtCurrentTeb()->ThreadLocalStoragePointer;
      v10 = v15;
      v13 = v12[TlsIndex];
      v16 = v15;
      if ( *(_BYTE *)(v13 + 8) == 0 )
        sub_1455DB994(v12, v11);
    }
    v18 = v17;
    sub_1410E6690(&v18, &v16);
    v8 = HIDWORD(v10) != 0;
  }
  else
  {
    if ( HIBYTE(dword_14AB7A314) != 0 )
      sub_1441CB4D0();
    v8 = false;
  }
  if ( v8 || (_DWORD)v15 != 0 || HIBYTE(dword_14AB7A314) == 1 )
  {
    sub_141406240((unsigned int)dword_14AB77E80, qword_14AB77E88);
    sub_144DB8710(&unk_14AB77B90);
    sub_1420B6170();
    sub_1411FC1E0();
  }
  HIBYTE(dword_14AB7A314) = 0;
  return sub_144D9DAB0(&unk_14AB77B98);
}

// ===== 140a04c80
// attributes: thunk
__int64 sub_140A04C80(void)
{
  return sub_140A04CB0();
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

// ===== 1441cb970
__int64 sub_1441CB970()
{
  __int64 v0; // rsi
  __int64 v1; // rbx

  sub_140004B40((__int64)&unk_14AB77B98);
  if ( dword_14AB77BD4 != 0 )
  {
    v0 = qword_14AB77BD8;
    v1 = 352LL * (unsigned int)dword_14AB77BD4;
    do
    {
      sub_1416F6B30(&unk_14AB77B90, v0);
      v0 += 352;
      v1 -= 352;
    }
    while ( v1 != 0 );
  }
  return sub_144D9DAB0(&unk_14AB77B98);
}

// ===== 14085e840
__int64 sub_14085E840()
{
  sub_142232FF0();
  return sub_140008E00(&unk_14AB7B190);
}
