
// ===== 142232c80
void sub_142232C80()
{
  unk_14AB7B151 = 0;
}

// ===== 1422332a0
void sub_1422332A0()
{
  byte_14AB7B156 = 0;
}

// ===== 1422332b0
__int64 __fastcall sub_1422332B0(__int64 a1, __int64 a2)
{
  _QWORD *ThreadLocalStoragePointer; // rcx
  __int64 result; // rax

  ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
  if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
    sub_1455DB994(ThreadLocalStoragePointer, a2);
  result = *(_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer;
  if ( (*(_BYTE *)(result + 4826) & 0x20) != 0 )
  {
    result = sub_142233430();
    byte_14AB7B155 = result;
  }
  return result;
}

// ===== 141c82210
void sub_141C82210()
{
  char *v0; // rcx

  for ( ; dword_14AB77B6C != 0; --dword_14AB77B6C )
  {
    if ( (*(unsigned __int8 (__fastcall **)(_QWORD, void *))(**(_QWORD **)qword_14AB77B70 + 8LL))(
           *(_QWORD *)qword_14AB77B70,
           &unk_14AB77B90) == 0 )
      break;
    unk_14AB7B151 = 257;
    v0 = (char *)qword_14AB77B70;
    if ( *(_QWORD *)qword_14AB77B70 != 0 )
    {
      (***(void (__fastcall ****)(_QWORD, __int64))qword_14AB77B70)(*(_QWORD *)qword_14AB77B70, 1);
      v0 = (char *)qword_14AB77B70;
    }
    memmove(v0, v0 + 8, 8LL * (unsigned int)dword_14AB77B6C - 8);
  }
}

// ===== 141f68560
__int64 sub_141F68560()
{
  __int64 result; // rax

  if ( byte_14AB7B0F6 == 1 )
  {
    result = sub_141BA5250(&unk_14AB77B90);
    byte_14AB7B0F6 = 0;
  }
  return result;
}

// ===== 1441cb8e0
__int64 sub_1441CB8E0()
{
  __int64 v0; // rsi

  sub_140004B40((__int64)&unk_14AB77B98);
  sub_141405270();
  sub_141913EE0();
  sub_1441CB330();
  if ( BYTE2(dword_14AB7A314) == 1 )
  {
    BYTE2(dword_14AB7A314) = 0;
    sub_140008E80(&unk_14AB77B90, 0);
    sub_1441CB970();
  }
  sub_140A04C80();
  sub_1441CB9E0();
  LOBYTE(dword_14AB7A314) = dword_14AB7A314 + 1;
  v0 = (unsigned int)sub_1420B6380();
  sub_1454CF590(v0);
  sub_14074A3B0((unsigned int)v0);
  sub_14544AC20();
  sub_1455CA660();
  sub_1441CBCC0();
  sub_1455CA7F0();
  return sub_144D9DAB0(&unk_14AB77B98);
}

// ===== 1404a90f0
__int64 sub_1404A90F0()
{
  int v0; // esi
  __int64 result; // rax

  v0 = dword_14AB7B114;
  result = sub_1452B36C0((unsigned int)dword_14AB7B114);
  if ( (((~v0 & 0xF00000) != 0) & (unsigned __int8)result) == 0 )
  {
    dword_14AB7B114 = dword_14AB7B118;
    return (unsigned int)dword_14AB7B118;
  }
  return result;
}

// ===== 1422333c0
__int64 __fastcall sub_1422333C0(__int64 a1)
{
  unsigned int v1; // ebp
  __int64 v2; // rsi
  unsigned __int16 v3; // bx
  int v5; // [rsp+20h] [rbp-28h] BYREF
  _WORD v6[18]; // [rsp+24h] [rbp-24h] BYREF

  v5 = 32;
  v2 = a1 + 704;
  v3 = *(_WORD *)(a1 + 12420);
  LOBYTE(v1) = *(_BYTE *)(a1 + 12422);
  sub_141B7EAF0(a1 + 704, v3, v1, 0, 32);
  v6[0] = v3;
  v6[1] = (unsigned __int8)v1;
  return sub_1441CCAE0(v2, v6, &v5, 1);
}

// ===== 1441c9b20
__int64 __fastcall sub_1441C9B20(__int64 a1)
{
  __int64 v2; // rdi
  __int64 v3; // r14
  __int64 v4; // rax
  int v5; // edx
  __int64 v6; // r15
  __int64 v7; // rdi
  __int64 v8; // r14
  __int64 v9; // rax
  __int64 v10; // rbx
  int v11; // eax
  __int64 v12; // rbx
  __int64 v13; // rdi
  __int64 v14; // rax
  int v15; // r8d
  __int16 v18; // [rsp+2Ah] [rbp-3Eh] BYREF
  char v19; // [rsp+2Ch] [rbp-3Ch] BYREF
  __int64 v20; // [rsp+30h] [rbp-38h] BYREF
  int v21; // [rsp+38h] [rbp-30h]

  sub_140004B40((__int64)&unk_14AB77B98);
  if ( *(_DWORD *)(a1 + 4) != 0 )
  {
    v2 = *(_QWORD *)(a1 + 8);
    v3 = 4LL * *(unsigned int *)(a1 + 4);
    do
    {
      v4 = sub_1420B60D0(v2);
      if ( v4 != 0 )
      {
        v5 = *(_DWORD *)(v4 + 20);
        v6 = v4;
        v20 = *(_QWORD *)(v4 + 24);
        v21 = v5;
        sub_1441C9C70(&v20);
        sub_14553C1D0(*(_DWORD *)(v6 + 36), *(_QWORD *)(v6 + 40));
        sub_145541860(*(unsigned int *)(v6 + 36), *(_QWORD *)(v6 + 40));
      }
      v2 += 4;
      v3 -= 4;
    }
    while ( v3 != 0 );
    if ( *(_DWORD *)(a1 + 4) != 0 )
    {
      v7 = *(_QWORD *)(a1 + 8);
      v8 = 4LL * *(unsigned int *)(a1 + 4);
      do
      {
        v9 = sub_1420B60D0(v7);
        if ( v9 != 0 )
        {
          v10 = v9;
          sub_14160BCA0(*(unsigned int *)(v9 + 36), *(_QWORD *)(v9 + 40));
          sub_1441C9FA0(*(unsigned int *)(v10 + 4), *(_QWORD *)(v10 + 8));
          sub_14193E810(v10 + 56);
        }
        v7 += 4;
        v8 -= 4;
      }
      while ( v8 != 0 );
      v11 = *(_DWORD *)(a1 + 4) - 1;
      if ( v11 >= 0 )
      {
        v12 = (unsigned int)v11 + 1LL;
        v13 = 4LL * (unsigned int)v11;
        while ( 1 )
        {
          v14 = sub_1420B60D0(v13 + *(_QWORD *)(a1 + 8));
          if ( v14 != 0 )
          {
            v15 = *(_DWORD *)(v14 + 48);
            if ( v15 != 0 )
              break;
          }
          v13 -= 4;
          if ( v12-- <= 1 )
            goto LABEL_18;
        }
        v18 = 0;
        sub_1419CFA60((unsigned int)&v19, 0, v15, 0, (__int64)&v18);
      }
    }
  }
LABEL_18:
  sub_141BA5250(&unk_14AB77B90);
  return sub_144D9DAB0(&unk_14AB77B98);
}
