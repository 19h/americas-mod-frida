
// ===== 142233820
const char *__fastcall sub_142233820(int a1, char a2)
{
  char v2; // dl
  const char *v3; // rcx
  const char *result; // rax

  v2 = a2 & 1;
  if ( a1 == 1 )
  {
    v3 = "CustomMappingKeyAS";
    result = "CustomMappingKey";
  }
  else
  {
    if ( a1 != 0 )
      return (char *)&ymmword_14678D19C.m256_f32[7] + 3;
    v3 = "CustomMappingPadAS";
    result = "CustomMappingPad";
  }
  return v2 != 0 ? v3 : result;
}

// ===== 1422339e0
__int64 __fastcall sub_1422339E0(unsigned int a1)
{
  unsigned int v2; // eax
  __int64 v3; // r8
  __int64 v4; // rcx
  __int64 v5; // r11
  __int64 v6; // r9
  __int64 v7; // r10
  __int64 v8; // r11
  __int64 v9; // rcx
  unsigned int i; // ecx
  unsigned int v11; // eax
  unsigned int v12; // esi
  unsigned __int64 v13; // rdx
  _BYTE v15[4]; // [rsp+2Ch] [rbp-54Ch] BYREF
  _QWORD v16[2]; // [rsp+30h] [rbp-548h] BYREF
  __m128i *v17; // [rsp+40h] [rbp-538h]
  __m128i v18[82]; // [rsp+50h] [rbp-528h] BYREF

  v17 = v18;
  v16[0] = 16;
  v18[0] = _mm_set1_epi8(128);
  v18[5] = v18[0];
  v18[10] = v18[0];
  v18[15] = v18[0];
  v18[20] = v18[0];
  v18[25] = v18[0];
  v18[30] = v18[0];
  v18[35] = v18[0];
  v18[40] = v18[0];
  v18[45] = v18[0];
  v18[50] = v18[0];
  v18[55] = v18[0];
  v18[60] = v18[0];
  v18[65] = v18[0];
  v18[70] = v18[0];
  v18[75] = v18[0];
  sub_140B1B050((__int64)&unk_14AB77B90, (__int64)v15, a1);
  sub_1441CC670(v15, v16);
  v2 = 16 * LODWORD(v16[0]);
  if ( 16 * LODWORD(v16[0]) != 0 )
  {
    v3 = 0;
    while ( __OFSUB__(0, v17[5 * ((unsigned int)v3 >> 4)].m128i_i8[v3 & 0xF]) )
    {
      v3 = (unsigned int)(v3 + 1);
      if ( v2 == (_DWORD)v3 )
      {
        v3 = v2;
        break;
      }
    }
  }
  else
  {
    v3 = 0;
  }
  v4 = (unsigned int)(16 * LODWORD(v16[0]));
  v5 = v3 & 0xF;
  v6 = 5 * v4;
  v7 = 80LL * ((unsigned int)v3 >> 4);
  if ( v7 + 4 * v5 == 5 * v4 )
    goto LABEL_19;
  v8 = v7 + 4 * v5 + 16;
  v6 = 5 * v4 + 16;
LABEL_9:
  v9 = *(unsigned int *)((char *)v17->m128i_u32 + v8);
  if ( (*(__int32 *)((_BYTE *)v17->m128i_i32 + v8) & 0xF000) != 0x3000 )
  {
    i = 16 * LODWORD(v16[0]);
    if ( (_DWORD)v3 == v2 )
      goto LABEL_18;
    for ( i = v3 + 1; ; ++i )
    {
      if ( i >= v2 )
      {
        if ( i == v2 )
        {
          i = 16 * LODWORD(v16[0]);
LABEL_18:
          v8 = 80LL * (i >> 4) + 4LL * (i & 0xF) + 16;
          v3 = i;
          if ( v8 == v6 )
          {
LABEL_19:
            v9 = 61440;
            break;
          }
          goto LABEL_9;
        }
      }
      else if ( !__OFSUB__(0, v17[5 * (i >> 4)].m128i_i8[i & 0xF]) )
      {
        goto LABEL_18;
      }
    }
  }
  v11 = sub_142233BF0(v9, v17, v3, v6);
  v12 = sub_142233C20(a1, v11);
  sub_1410E6EC0(v16);
  if ( v18 != v17 && v17 != nullptr )
    operator delete(v17, v13);
  return v12;
}

// ===== 142233c20
__int64 __fastcall sub_142233C20(unsigned int a1, int a2)
{
  int v2; // edi
  _WORD v4[10]; // [rsp+24h] [rbp-14h] BYREF

  v2 = 857 * a2;
  sub_140B1B050((__int64)&unk_14AB77B90, (__int64)v4, a1);
  return DWORD1(xmmword_147451170) + v2 + (unsigned int)v4[0] + 1;
}

// ===== 142233c90
__int64 __fastcall sub_142233C90(unsigned int a1)
{
  __int64 v1; // rax
  unsigned int v2; // eax

  v1 = sub_1441CC760(&unk_14AB77B90, a1);
  if ( v1 == 0 || *(_DWORD *)(v1 + 28) == 0 )
    return (unsigned int)(DWORD1(xmmword_147451170) + 1);
  v2 = sub_142232AA0(*(unsigned int *)(v1 + 4));
  return sub_1422339B0(v2);
}

// ===== 142232ff0
__int64 sub_142232FF0()
{
  unsigned int v0; // esi
  unsigned int v1; // esi
  __int64 v2; // rdx
  _QWORD *ThreadLocalStoragePointer; // rcx
  unsigned int v4; // esi
  __int64 *v5; // rax
  __int64 v6; // r8
  __int64 v7; // rdx
  unsigned int v8; // eax
  int v9; // r9d
  unsigned int v10; // esi
  __int64 v12; // [rsp+38h] [rbp-20h] BYREF
  __int64 v13[3]; // [rsp+40h] [rbp-18h] BYREF

  sub_140004B40((__int64)&unk_14AB77B38);
  sub_142232C80();
  sub_1422332A0();
  sub_1422332B0();
  sub_141C82210();
  sub_141F68560();
  dword_14AB7B118 = dword_14AB7B114;
  dword_14AB7B114 = dword_149AB14C0;
  byte_14AB7B0F5 = 0;
  sub_1441CB8E0();
  sub_1404A90F0();
  if ( byte_147453DB8 != 1 || (unsigned __int8)sub_145071940() == 0 )
  {
    sub_142233300(397, &unk_14AB7B100);
    sub_142233300(375, &unk_14AB7B104);
    sub_142233300(394, &unk_14AB7B108);
    sub_142233300(412, &unk_14AB7B10C);
    sub_142233300(1, &unk_14AB7B110);
  }
  if ( unk_14AB7B154 == 1 )
    *(__int16 *)((char *)&word_14AB7B152 + 1) = 0;
  if ( word_14AB7B152 == 257 )
  {
    LOBYTE(word_14AB7B152) = 0;
    unk_14AB7B154 = 1;
  }
  v0 = qword_14AB7B0EC;
  if ( v0 <= (unsigned int)sub_144E4BA80() )
  {
    if ( byte_14AB7B0F4 == 1 )
      byte_14AB7B0F4 = (_DWORD)qword_14AB7B0EC != 0;
    qword_14AB7B0EC = 0x100000000LL;
  }
  else
  {
    sub_140008E10(&unk_14AB77B90, (char *)&qword_14AB7B0EC + 4);
    byte_14AB7B0F4 = 1;
  }
  v1 = dword_14AB7B0F8;
  if ( v1 <= (unsigned int)sub_144E4BA80() )
    dword_14AB7B0F8 = 0;
  else
    sub_1422333C0(&unk_14AB778D0);
  byte_14AB7B0D8 = 0;
  ThreadLocalStoragePointer = NtCurrentTeb()->ThreadLocalStoragePointer;
  if ( *(_BYTE *)(ThreadLocalStoragePointer[TlsIndex] + 8LL) == 0 )
    sub_1455DB994(ThreadLocalStoragePointer, v2);
  if ( (*(_BYTE *)(*(_QWORD *)NtCurrentTeb()->ThreadLocalStoragePointer + 4826LL) & 0x20) != 0 )
  {
    LOBYTE(v2) = BYTE1(dword_14AB7A314);
    sub_14501BDA0(qword_14AB77BD8, v2, v13, word_14AB7A3E0, byte_14AB7A3E2);
    v4 = dword_14A9B3F50;
    v5 = sub_14501BC50(v13[0]);
    if ( (unsigned __int8)sub_140763780((__int64)v5, 0, v6, v4) != 0 )
    {
      LOBYTE(v7) = BYTE1(dword_14AB7A314);
      sub_14501BDA0(qword_14AB77BD8, v7, &v12, word_14AB7A3E0, byte_14AB7A3E2);
      v8 = (unsigned int)sub_14501BC50(v12);
      if ( (unsigned __int8)sub_140B600C0(v8, 0, 250, v9, v4, 0) == 0 )
        byte_14AB7B150 ^= 1u;
    }
  }
  v10 = dword_14AB7B118;
  if ( (unsigned __int8)sub_1452B36C0((unsigned int)dword_14AB7B118) != 0
    && (v10 & 0xF00000) != 0xF00000
    && (_BYTE)v10 != (_BYTE)dword_14AB7B114 )
  {
    sub_140539810(v10);
  }
  sub_140C15E10();
  return sub_144D9DAB0(&unk_14AB77B38);
}

// ===== 142233300
void __fastcall sub_142233300(unsigned int a1, _DWORD *a2)
{
  __int64 v3; // rbx
  unsigned int v4; // esi
  __int64 v5; // rdx
  __int64 *v6; // rax
  unsigned __int8 v7; // cl
  _WORD v8[2]; // [rsp+34h] [rbp-34h] BYREF
  __int64 v9[6]; // [rsp+38h] [rbp-30h] BYREF

  if ( *a2 != 0 )
  {
    if ( (v3 = a1,
          v4 = sub_144E4BA80(),
          LOBYTE(v5) = BYTE1(dword_14AB7A314),
          sub_14501BDA0(qword_14AB77BD8, v5, v9, word_14AB7A320[2 * v3], word_14AB7A320[2 * v3 + 1]),
          *((_BYTE *)(v6 = sub_14501BC50(v9[0])) + 69) == 1)
      && (*((_BYTE *)v6 + 70) & 1) == 0
      || *a2 + 1000 <= v4 )
    {
      v7 = *((_BYTE *)&unk_14AB778D0 + 4 * v3 + 10834);
      v8[0] = *((_WORD *)&unk_14AB778D0 + 2 * v3 + 5416);
      v8[1] = v7;
      sub_1441CC420(&unk_14AB77B90, v8);
      *a2 = 0;
    }
  }
}

// ===== 142234200
void __fastcall sub_142234200(__int16 a1, unsigned __int8 a2)
{
  volatile signed __int32 **v2; // rdx
  char *v3; // rsi
  __int64 v4; // r14
  __int64 v5; // r15
  __int64 v6; // rdi
  __int64 v7; // rax
  __int64 v8; // rcx
  _WORD v9[2]; // [rsp+2Ch] [rbp-BCh] BYREF
  __int64 v10; // [rsp+30h] [rbp-B8h] BYREF
  char *v11; // [rsp+38h] [rbp-B0h]
  _BYTE v12[168]; // [rsp+40h] [rbp-A8h] BYREF

  v9[0] = a1;
  v9[1] = a2;
  v11 = v12;
  v10 = 8;
  sub_1403D3F80(&unk_14AB77B90, v9, &v10);
  v3 = v11;
  if ( HIDWORD(v10) != 0 )
  {
    v4 = 16LL * HIDWORD(v10);
    v5 = 0;
    do
    {
      v6 = *(_QWORD *)&v3[v5 + 8];
      if ( (**(unsigned __int8 (__fastcall ***)(__int64, __int64))v6)(v6, 695493309) != 0 )
        sub_1441C5940(*(unsigned int *)(v6 + 76), *(_QWORD *)(v6 + 80));
      v5 += 16;
    }
    while ( v4 != v5 );
    v3 = v11;
    if ( HIDWORD(v10) != 0 )
    {
      v7 = 16LL * HIDWORD(v10);
      v8 = 0;
      do
      {
        v2 = (volatile signed __int32 **)&v3[v8];
        if ( *(_QWORD *)&v3[v8 + 8] != 0 )
          _InterlockedDecrement(*v2);
        v8 += 16;
        *(_OWORD *)v2 = 0;
      }
      while ( v7 != v8 );
      v3 = v11;
    }
  }
  HIDWORD(v10) = 0;
  if ( v12 != v3 && v3 != nullptr )
    operator delete(v3, (unsigned __int64)v2);
}

// ===== 1423bf890
char __fastcall sub_1423BF890(__int64 a1, __int64 a2, __int64 a3, __int64 a4)
{
  __int64 v5; // rdi
  __int64 v6; // r15
  __int64 v7; // rbx
  bool v8; // bp
  __int64 v9; // rax
  bool v10; // zf
  _BYTE *v11; // r12
  __int64 v12; // rbx
  __int64 v13; // rax
  __int64 v14; // rax
  __int64 v15; // r14
  __int64 v16; // r15
  int v18; // [rsp+30h] [rbp-148h] BYREF
  int v19; // [rsp+34h] [rbp-144h] BYREF
  int v20; // [rsp+38h] [rbp-140h] BYREF
  int v21; // [rsp+3Ch] [rbp-13Ch] BYREF
  __int64 v22; // [rsp+40h] [rbp-138h] BYREF
  __int64 v23; // [rsp+48h] [rbp-130h]
  __int64 v24; // [rsp+58h] [rbp-120h] BYREF
  __int64 v25; // [rsp+60h] [rbp-118h]
  __m256 *v26; // [rsp+68h] [rbp-110h]
  __int64 v27; // [rsp+70h] [rbp-108h]
  __m256 v28[6]; // [rsp+78h] [rbp-100h] BYREF
  int v29; // [rsp+138h] [rbp-40h]

  sub_144EC8B40(a1, a2, a3, a4);
  v5 = sub_1411407A0();
  v6 = qword_149E24E10;
  v28[0] = (__m256)0LL;
  v28[5] = v28[0];
  v28[4] = v28[0];
  v28[3] = v28[0];
  v28[2] = v28[0];
  v28[1] = v28[0];
  v29 = 1;
  v28[0].m256_f32[0] = -2.3029292e-23f;
  v26 = v28;
  v27 = 1;
  sub_140593210(*(_DWORD *)(v5 + 8), *(_QWORD *)(v5 + 16), (unsigned int)&v22, (unsigned int)v28, 1);
  v7 = v22;
  v8 = v23 == 0;
  sub_1405932B0();
  LOBYTE(v9) = v8 || v7 == 0;
  if ( (_BYTE)v9 != 0 )
    goto LABEL_8;
  if ( (unsigned __int8)sub_14006E5D0(*(_QWORD *)(v6 + 32), *(unsigned __int16 *)(v6 + 40), 3293188311LL) != 0 )
  {
    sub_1406AFFB0(*(_QWORD *)(v6 + 32), *(unsigned __int16 *)(v6 + 40), &v22, 3293188311LL);
    v10 = (_DWORD)v22 == 1252424067;
    v11 = (_BYTE *)(a1 + 4411);
    *(_BYTE *)(a1 + 4411) = (_DWORD)v22 != 1252424067;
    if ( v10 )
      goto LABEL_4;
  }
  else
  {
    v11 = (_BYTE *)(a1 + 4411);
    if ( (*(_BYTE *)(a1 + 4411) & 1) == 0 )
      goto LABEL_4;
  }
  v15 = sub_144F97130(112);
  sub_1458696B0(v15, v7);
  *(_QWORD *)(a1 + 4376) = v15;
  v23 = v15;
  v22 = 0x1461CBD30LL;
  v21 = -1713456700;
  sub_14583EF00(v5, &v22, &v21);
  v24 = 0x146316E20LL;
  v25 = -1577519062;
  v20 = -1713456700;
  sub_14583EF00(v5, &v24, &v20);
  *(_DWORD *)a1 = HIDWORD(v25);
LABEL_4:
  v9 = sub_140593240(v7);
  if ( v9 != 0 )
  {
    v12 = v9;
    v19 = 196255878;
    v13 = sub_142A82410(v9, &v19);
    v14 = sub_1423BFB60(v13);
    if ( v14 != 0 )
      *(_QWORD *)(v14 + 544) = sub_144F66800(1u, (__int64)"INPUT_FEED_INTERACT_HOLD");
    sub_142331C00(&v22);
    v9 = sub_142A823D0(v12, &v22);
    if ( v9 != 0 )
    {
      v16 = v9;
      sub_1457E5CD0(&v24, 0);
      LOBYTE(v9) = sub_140591110(v16, &v24);
      if ( *v11 == 1 )
      {
        sub_1457E5C30(&v22, v16, 0);
        v18 = -1713456700;
        LOBYTE(v9) = sub_14583EF00(v5, &v22, &v18);
      }
    }
  }
LABEL_8:
  *(_BYTE *)(a1 + 4410) = 1;
  return v9;
}
