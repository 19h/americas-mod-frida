
// ===== 1401d6660
__int64 __fastcall sub_1401D6660(__int64 a1)
{
  __int64 result; // rax

  if ( (unsigned __int8)sub_1401D66C0() != 0 )
  {
    sub_1401D66B0(a1);
    result = sub_1401D67C0(a1);
  }
  else
  {
    sub_145091DD0(a1, &dword_14A9B3F54);
    result = sub_1401D6790(a1);
  }
  *(_BYTE *)(a1 + 344) |= 8u;
  return result;
}

// ===== 1401d6990
__int64 __fastcall sub_1401D6990(__int64 a1, char a2)
{
  __int64 result; // rax

  *(_BYTE *)(a1 + 65) = a2;
  result = *(unsigned int *)(a1 + 28);
  if ( a2 != 0 )
  {
    if ( (_DWORD)result == 0 )
      return sub_1401D69C0();
  }
  else if ( (unsigned int)result >= 4 )
  {
    *(_DWORD *)(a1 + 28) = 0;
    return sub_140EE8E30();
  }
  return result;
}

// ===== 1401d67c0
__int64 __fastcall sub_1401D67C0(__int64 a1)
{
  __int64 result; // rax
  __int64 *v3; // r12
  __int64 *v4; // r13
  __int64 v5; // rcx
  _BYTE *v6; // rcx
  __int64 v7; // rbp
  __int64 v8; // rbx
  __int64 v9; // rdx
  __int64 v10; // rbx
  __int64 v11; // rdi
  __int64 v12; // r14
  __int64 v13; // rbx
  __int64 v14; // rbp
  int v15; // [rsp+24h] [rbp-E4h] BYREF
  __int64 v16; // [rsp+28h] [rbp-E0h] BYREF
  unsigned int v17; // [rsp+34h] [rbp-D4h]
  _QWORD v18[25]; // [rsp+40h] [rbp-C8h] BYREF

  if ( *(_DWORD *)(a1 + 332) != 0 )
  {
    v10 = *(_QWORD *)(a1 + 336);
    v11 = 8LL * *(unsigned int *)(a1 + 332);
    v12 = 0;
    do
    {
      (*(void (__fastcall **)(_QWORD, __int64))(**(_QWORD **)(v10 + v12) + 64LL))(*(_QWORD *)(v10 + v12), a1);
      v12 += 8;
    }
    while ( v11 != v12 );
  }
  v18[0] = 32;
  result = *(unsigned int *)(a1 + 4);
  if ( *(_DWORD *)(a1 + 4) != 0 )
  {
    v3 = *(__int64 **)(a1 + 8);
    v4 = &v3[result];
    do
    {
      sub_1452467C0(*(unsigned int *)(*(_QWORD *)(*v3 + 16) + 4LL), *(_QWORD *)(*(_QWORD *)(*v3 + 16) + 8LL), v18);
      result = sub_1401D6AB0(a1, v18);
      v5 = *v3;
      if ( (_BYTE)result != 0 )
      {
        sub_1401D6990(v5, 1);
        result = *v3;
        v6 = *(_BYTE **)(*v3 + 8);
        if ( v6[8] != 0 || (_BYTE)(result = (*(__int64 (__fastcall **)(_BYTE *))(*(_QWORD *)v6 + 40LL))(v6)) != 0 )
        {
          if ( HIDWORD(v18[0]) != 0 )
          {
            v13 = 4LL * HIDWORD(v18[0]);
            v14 = 0;
            do
            {
              v15 = *(_DWORD *)((char *)&v18[1] + v14);
              sub_145091FF0(&dword_14AB77E80, &v16, &v15);
              result = sub_1401D69D0(
                         120LL * (v17 & 0xF) + v16 + 1936LL * (v17 >> 4) + 24,
                         120LL * (v17 & 0xF) + v16 + 1936LL * (v17 >> 4) + 40,
                         *v3);
              v14 += 4;
            }
            while ( v13 != v14 );
          }
        }
        else if ( HIDWORD(v18[0]) != 0 )
        {
          v7 = 4LL * HIDWORD(v18[0]);
          v8 = 0;
          do
          {
            v15 = *(_DWORD *)((char *)&v18[1] + v8);
            sub_145091FF0(&dword_14AB77E80, &v16, &v15);
            v9 = 120LL * (v17 & 0xF) + v16 + 1936LL * (v17 >> 4) + 24;
            result = sub_1401D69D0(v9, v9, *v3);
            v8 += 4;
          }
          while ( v7 != v8 );
        }
      }
      else if ( *(_BYTE *)(v5 + 65) == 1 )
      {
        result = sub_1401D6990(v5, 0);
      }
      ++v3;
      HIDWORD(v18[0]) = 0;
    }
    while ( v3 != v4 );
  }
  return result;
}

// ===== 141405470
__int64 __fastcall sub_141405470(__int64 a1, __int64 a2)
{
  unsigned int v2; // ebp
  __int64 *v3; // rbx
  unsigned int v4; // r12d
  __int64 result; // rax
  __int64 *v8; // r15
  unsigned int v9; // ebp
  __int64 v10; // r14
  __int64 v11; // rax
  __int64 v12; // rax
  int v13; // ebx
  void *v14; // rcx
  unsigned __int64 v15; // rdx
  __int64 v16; // r15
  __int64 v17; // r14
  __int64 v18; // rax
  __int64 v19; // r12
  __int64 v20; // rdx
  __int64 v21; // r13
  __int64 v22; // rcx
  __int64 v23; // r14
  __int16 v24; // [rsp+24h] [rbp-44h] BYREF
  char v25; // [rsp+26h] [rbp-42h]
  char v26; // [rsp+27h] [rbp-41h]

  v2 = *(_DWORD *)(a2 + 4);
  v3 = *(__int64 **)(a2 + 8);
  v4 = *(_DWORD *)(a1 + 4);
  result = v4 + (unsigned int)sub_141405600(v2, v3);
  if ( *(_DWORD *)a1 < (unsigned int)result )
  {
    v13 = result;
    if ( (unsigned int)result <= 1 )
    {
      result = a1 + 16;
    }
    else
    {
      result = sub_144D9C140(8, 8LL * (unsigned int)result);
      v4 = *(_DWORD *)(a1 + 4);
    }
    if ( v4 != 0 )
    {
      v16 = *(_QWORD *)(a1 + 8);
      v17 = result;
      v18 = 0;
      v19 = 8LL * v4;
      do
      {
        if ( v18 + v17 != 0 )
        {
          v20 = *(_QWORD *)(v16 + v18);
          *(_QWORD *)(v16 + v18) = 0;
          *(_QWORD *)(v18 + v17) = v20;
        }
        v18 += 8;
      }
      while ( v19 != v18 );
      v21 = 0;
      do
      {
        v22 = *(_QWORD *)(v16 + v21);
        if ( v22 != 0 )
          (*(void (__fastcall **)(__int64, __int64))(*(_QWORD *)v22 + 24LL))(v22, 1);
        v21 += 8;
        result = v17;
      }
      while ( v19 != v21 );
    }
    v14 = *(void **)(a1 + 8);
    v15 = a1 + 16;
    LOBYTE(v15) = a1 + 16 == (_QWORD)v14;
    if ( ((unsigned __int8)v15 | (v14 == nullptr)) == 0 )
    {
      v23 = result;
      operator delete(v14, v15);
      result = v23;
    }
    *(_QWORD *)(a1 + 8) = result;
    *(_DWORD *)a1 = v13;
    v3 = *(__int64 **)(a2 + 8);
    v2 = *(_DWORD *)(a2 + 4);
  }
  if ( v2 != 0 )
  {
    v8 = &v3[3 * v2];
    do
    {
      result = v3[1];
      if ( *(_DWORD *)(result + 4) != 0 )
      {
        v9 = 0;
        do
        {
          v10 = *v3;
          v24 = *(_WORD *)(a1 + 300);
          v25 = *(_BYTE *)(a1 + 302);
          v26 = 0;
          v11 = sub_1414055F0(*(_QWORD *)(result + 8), v9);
          v12 = (*(__int64 (__fastcall **)(__int64, __int64, __int16 *))(*(_QWORD *)v10 + 32LL))(v10, v11, &v24);
          sub_141405790(a1, v12);
          result = v3[1];
          ++v9;
        }
        while ( v9 < *(_DWORD *)(result + 4) );
      }
      v3 += 3;
    }
    while ( v3 != v8 );
  }
  return result;
}

// ===== 141405af0
void __fastcall sub_141405AF0(__int64 a1, __int64 a2)
{
  unsigned __int64 v3; // rdx
  char *v4; // rbp
  unsigned int v5; // r13d
  char *v6; // r15
  unsigned int v7; // eax
  char *v8; // rdi
  int v9; // r15d
  unsigned int v10; // r15d
  char *v11; // rbx
  __int64 v12; // rbp
  __int64 v13; // r13
  __int64 v14; // xmm0_8
  __int64 v15; // xmm0_8
  __int64 v16; // rax
  char *v17; // rbx
  unsigned int *v18; // rdi
  __int64 v19; // rax
  __int64 v20; // rcx
  unsigned int v21; // r8d
  unsigned int v22; // r9d
  unsigned int v23; // ecx
  __m128i v24; // xmm0
  __int64 v25; // rcx
  __m128i v26; // xmm1
  __m128i v27; // xmm2
  __int32 v28; // r10d
  __int64 v30; // r10
  __m128i v36; // xmm1
  unsigned int v37; // ecx
  __int64 v38; // rax
  __int64 v39; // rcx
  unsigned int *v40; // rdi
  __int64 v41; // rax
  __int64 v42; // rcx
  unsigned int v43; // r8d
  unsigned int v44; // r9d
  unsigned int v45; // ecx
  __m128i v46; // xmm0
  __int64 v47; // rcx
  __m128i v48; // xmm1
  __m128i v49; // xmm2
  __int32 v50; // r10d
  __int64 v52; // r10
  __m128i v53; // xmm1
  unsigned int v54; // ecx
  __int64 v55; // rax
  __int64 v56; // rcx
  __int64 v57; // rdi
  __int64 v58; // rcx
  __int64 v59; // rax
  __m128i *v60; // r9
  void *v61; // rcx
  char *v62; // rcx
  __int64 v63; // r9
  char *v64; // r8
  __int64 v65; // r15
  __int64 *v66; // r12
  __int64 *v67; // r11
  __int64 v68; // rbp
  __int64 v69; // r14
  __int64 *v70; // r13
  __int64 v71; // rbx
  unsigned int v72; // eax
  __int64 v73; // rdi
  __int64 v74; // rax
  int v75; // edx
  unsigned __int64 v76; // rdx
  char *v77; // rcx
  char *v78; // rcx
  __int64 v79; // rax
  __m128i *v80; // r9
  __int64 v81; // rax
  char *v82; // [rsp+28h] [rbp-410h]
  int v83; // [rsp+28h] [rbp-410h]
  unsigned int v84; // [rsp+30h] [rbp-408h]
  char *v85; // [rsp+30h] [rbp-408h]
  char *v86; // [rsp+38h] [rbp-400h]
  char *v87; // [rsp+38h] [rbp-400h]
  __int64 v88; // [rsp+40h] [rbp-3F8h] BYREF
  char *v89; // [rsp+48h] [rbp-3F0h]
  char v90; // [rsp+50h] [rbp-3E8h] BYREF
  __int64 *v91; // [rsp+58h] [rbp-3E0h]
  char *v92; // [rsp+60h] [rbp-3D8h]
  __int64 v93; // [rsp+68h] [rbp-3D0h]
  char *v94; // [rsp+70h] [rbp-3C8h]
  _BYTE v95[960]; // [rsp+78h] [rbp-3C0h] BYREF

  *(_DWORD *)(a2 + 4) = 0;
  v89 = &v90;
  v88 = 1;
  sub_1441C64B0(a1, &v88);
  v94 = v95;
  v93 = 16;
  if ( HIDWORD(v88) != 0 )
  {
    v4 = v89;
    v5 = 0;
    v6 = &v89[8 * HIDWORD(v88)];
    v86 = v6;
    do
    {
      if ( *(_DWORD *)v4 != 0 && *((_DWORD *)v4 + 1) != 0 )
      {
        v7 = HIDWORD(v93);
        if ( HIDWORD(v93) == (_DWORD)v93 )
        {
          v8 = v95;
          v9 = HIDWORD(v93) >> 1;
          if ( HIDWORD(v93) < 2 )
            v9 = 1;
          v10 = HIDWORD(v93) + v9;
          if ( v10 >= 0x11 )
          {
            v8 = (char *)sub_144D9C140(8, 56LL * v10);
            v7 = HIDWORD(v93);
          }
          v11 = v94;
          if ( v7 != 0 )
          {
            v84 = v5;
            v82 = v4;
            v12 = 0;
            v13 = 56LL * v7;
            do
            {
              if ( &v8[v12] != nullptr )
              {
                *(_QWORD *)&v8[v12] = 2;
                v14 = *(_QWORD *)&v11[v12];
                v3 = HIDWORD(v14);
                if ( HIDWORD(v14) != 0 && (unsigned int)v14 < 3 )
                {
                  if ( HIDWORD(v14) >= 3 )
                    *(_DWORD *)&v8[v12] = HIDWORD(v14);
                  memcpy(&v8[v12 + 8], &v11[v12 + 8], 8LL * HIDWORD(v14));
                  v14 = *(_QWORD *)&v11[v12];
                }
                *(_QWORD *)&v8[v12] = v14;
                *(_QWORD *)&v11[v12] = 2;
                *(_QWORD *)&v8[v12 + 24] = 2;
                v15 = *(_QWORD *)&v11[v12 + 24];
                LOBYTE(v3) = HIDWORD(v15) == 0;
                if ( HIDWORD(v15) != 0 && (unsigned int)v15 < 3 )
                {
                  if ( HIDWORD(v15) >= 3 )
                    *(_DWORD *)&v8[v12 + 24] = HIDWORD(v15);
                  memcpy(&v8[v12 + 32], &v11[v12 + 32], 8LL * HIDWORD(v15));
                  v15 = *(_QWORD *)&v11[v12 + 24];
                }
                *(_QWORD *)&v8[v12 + 24] = v15;
                *(_QWORD *)&v11[v12 + 24] = 2;
                *(_DWORD *)&v8[v12 + 48] = *(_DWORD *)&v11[v12 + 48];
                *(_DWORD *)&v8[v12 + 52] = *(_DWORD *)&v11[v12 + 52];
              }
              v12 += 56;
            }
            while ( v13 != v12 );
            v16 = 0;
            do
            {
              *(_QWORD *)&v11[v16 + 24] = 2;
              *(_QWORD *)&v11[v16] = 2;
              v16 += 56;
            }
            while ( v13 != v16 );
            v11 = v94;
            v5 = v84;
            v4 = v82;
          }
          if ( v95 != v11 && v11 != nullptr )
            operator delete(v11, v3);
          v94 = v8;
          LODWORD(v93) = v10;
          v6 = v86;
          v7 = HIDWORD(v93);
        }
        else
        {
          v8 = v94;
        }
        HIDWORD(v93) = v7 + 1;
        v17 = &v8[56 * v7];
        if ( v8 != nullptr )
        {
          *(_QWORD *)v17 = 2;
          *((_QWORD *)v17 + 3) = 2;
          *((_QWORD *)v17 + 6) = 0;
        }
        *((_QWORD *)v17 + 6) = *(_QWORD *)v4;
        v18 = (unsigned int *)qword_14AB77CD0;
        if ( qword_14AB77CD0 != 0 )
        {
          if ( (unsigned __int8)sub_140006170(*(unsigned int *)(qword_14AB77CD0 + 4)) != 0 )
          {
            v19 = sub_14014A7B0(*v18, *((_QWORD *)v18 + 1), *(unsigned int *)v4);
            if ( v19 != 0 )
            {
              v20 = *((unsigned int *)v17 + 1);
              *((_DWORD *)v17 + 1) = v20 + 1;
              *(_QWORD *)&v17[8 * v20 + 8] = v19;
            }
          }
          if ( (unsigned __int8)sub_140006170((unsigned int)dword_14AB77CEC) != 0 )
          {
            v3 = (unsigned int)dword_14AB77CE8;
            if ( dword_14AB77CE8 != 0 )
            {
              v21 = *((_DWORD *)v4 + 1);
              v3 = (unsigned int)(dword_14AB77CE8 - 1);
              v22 = v21;
              LOBYTE(v22) = v21 & 0x7F;
              v23 = v21 >> 7;
              v24 = _mm_broadcastb_epi8((__m128i)v22);
              while ( 1 )
              {
                v25 = (unsigned int)v3 & v23;
                v26 = *(__m128i *)(qword_14AB77CF0 + 400 * v25);
                v27 = _mm_cmpeq_epi8(v26, v24);
                v28 = _mm_movemask_epi8(v27);
                if ( v28 != 0 )
                  break;
LABEL_43:
                v36 = _mm_sign_epi8(v26, v26);
                if ( _mm_movemask_epi8(v36) != 0 )
                  goto LABEL_47;
                v23 = v25 + 1;
              }
              _R11D = (unsigned __int16)v28;
              while ( 1 )
              {
                v30 = __tzcnt(_R11D);
                if ( *(_DWORD *)(qword_14AB77CF0 + 400 * v25 + 16 + 24 * v30) == v21 )
                  break;
                __asm { blsr    r11d, r11d }
                if ( _ZF )
                  goto LABEL_43;
              }
              v37 = v30 | (16 * v25);
              if ( v37 != -1 )
              {
                v38 = 400LL * (v37 >> 4) + qword_14AB77CF0 + 24 * (v30 & 0xF) + 24;
                v39 = *((unsigned int *)v17 + 7);
                v3 = (unsigned int)(v39 + 1);
                *((_DWORD *)v17 + 7) = v3;
                *(_QWORD *)&v17[8 * v39 + 32] = v38;
              }
            }
          }
        }
LABEL_47:
        v40 = (unsigned int *)qword_14AB77DA0;
        if ( qword_14AB77DA0 != 0 )
        {
          if ( (unsigned __int8)sub_140006170(*(unsigned int *)(qword_14AB77DA0 + 4)) != 0 )
          {
            v41 = sub_14014A7B0(*v40, *((_QWORD *)v40 + 1), *(unsigned int *)v4);
            if ( v41 != 0 )
            {
              v42 = *((unsigned int *)v17 + 1);
              *((_DWORD *)v17 + 1) = v42 + 1;
              *(_QWORD *)&v17[8 * v42 + 8] = v41;
            }
          }
          if ( (unsigned __int8)sub_140006170((unsigned int)dword_14AB77DBC) != 0 )
          {
            v3 = (unsigned int)dword_14AB77DB8;
            if ( dword_14AB77DB8 != 0 )
            {
              v43 = *((_DWORD *)v4 + 1);
              v3 = (unsigned int)(dword_14AB77DB8 - 1);
              v44 = v43;
              LOBYTE(v44) = v43 & 0x7F;
              v45 = v43 >> 7;
              v46 = _mm_broadcastb_epi8((__m128i)v44);
              while ( 1 )
              {
                v47 = (unsigned int)v3 & v45;
                v48 = *(__m128i *)(qword_14AB77DC0 + 400 * v47);
                v49 = _mm_cmpeq_epi8(v48, v46);
                v50 = _mm_movemask_epi8(v49);
                if ( v50 != 0 )
                  break;
LABEL_58:
                v53 = _mm_sign_epi8(v48, v48);
                if ( _mm_movemask_epi8(v53) != 0 )
                  goto LABEL_62;
                v45 = v47 + 1;
              }
              _R11D = (unsigned __int16)v50;
              while ( 1 )
              {
                v52 = __tzcnt(_R11D);
                if ( *(_DWORD *)(qword_14AB77DC0 + 400 * v47 + 16 + 24 * v52) == v43 )
                  break;
                __asm { blsr    r11d, r11d }
                if ( _ZF )
                  goto LABEL_58;
              }
              v54 = v52 | (16 * v47);
              if ( v54 != -1 )
              {
                v55 = 400LL * (v54 >> 4) + qword_14AB77DC0 + 24 * (v52 & 0xF) + 24;
                v56 = *((unsigned int *)v17 + 7);
                v3 = (unsigned int)(v56 + 1);
                *((_DWORD *)v17 + 7) = v3;
                *(_QWORD *)&v17[8 * v56 + 32] = v55;
              }
            }
          }
        }
LABEL_62:
        v5 += *((_DWORD *)v17 + 1) * *((_DWORD *)v17 + 7);
      }
      v4 += 8;
    }
    while ( v4 != v6 );
    if ( *(_DWORD *)a2 < v5 )
    {
      if ( v5 <= 0xC )
        v57 = a2 + 16;
      else
        v57 = sub_144D9C140(8, 24LL * v5);
      if ( *(_DWORD *)(a2 + 4) != 0 )
      {
        v3 = 0;
        v58 = 24LL * *(unsigned int *)(a2 + 4);
        v59 = *(_QWORD *)(a2 + 8) + 20LL;
        do
        {
          if ( v3 + v57 != 0 )
          {
            v60 = (__m128i *)(v59 + v3 - 20);
            *(__m128i *)(v3 + v57) = *v60;
            *(_DWORD *)(v57 + v3 + 16) = v60[1].m128i_i32[0];
            *(_DWORD *)(v57 + v3 + 20) = *(_DWORD *)(v59 + v3);
          }
          v3 += 24LL;
        }
        while ( v58 != v3 );
      }
      v61 = *(void **)(a2 + 8);
      LOBYTE(v3) = a2 + 16 == (_QWORD)v61 || v61 == nullptr;
      if ( (_BYTE)v3 == 0 )
        operator delete(v61, v3);
      *(_QWORD *)(a2 + 8) = v57;
      *(_DWORD *)a2 = v5;
    }
  }
  v62 = v94;
  if ( HIDWORD(v93) != 0 )
  {
    v63 = a2 + 16;
    v64 = &v94[56 * HIDWORD(v93)];
    do
    {
      if ( *((_DWORD *)v62 + 1) != 0 )
      {
        v65 = (__int64)&v62[8 * *((unsigned int *)v62 + 1) + 8];
        v66 = (__int64 *)(v62 + 8);
        v67 = (__int64 *)(v62 + 32);
        do
        {
          if ( *((_DWORD *)v62 + 7) != 0 )
          {
            v68 = *v66;
            v69 = (__int64)&v62[8 * *((unsigned int *)v62 + 7) + 32];
            v70 = v67;
            do
            {
              v71 = *v70;
              v72 = *(_DWORD *)(a2 + 4);
              if ( v72 == *(_DWORD *)a2 )
              {
                v73 = v63;
                v91 = v67;
                v92 = v64;
                v87 = v62;
                v85 = (char *)v63;
                v75 = v72 >> 1;
                if ( v72 < 2 )
                  v75 = 1;
                v76 = v72 + v75;
                v83 = v76;
                if ( (unsigned int)v76 >= 0xD )
                {
                  v73 = sub_144D9C140(8, 24LL * (unsigned int)v76);
                  v72 = *(_DWORD *)(a2 + 4);
                }
                v77 = *(char **)(a2 + 8);
                if ( v72 != 0 )
                {
                  v78 = v77 + 20;
                  v76 = 0;
                  v79 = 24LL * v72;
                  do
                  {
                    if ( v76 + v73 != 0 )
                    {
                      v80 = (__m128i *)&v78[v76 - 20];
                      *(__m128i *)(v76 + v73) = *v80;
                      *(_DWORD *)(v73 + v76 + 16) = v80[1].m128i_i32[0];
                      *(_DWORD *)(v73 + v76 + 20) = *(_DWORD *)&v78[v76];
                    }
                    v76 += 24LL;
                  }
                  while ( v79 != v76 );
                  v77 = *(char **)(a2 + 8);
                }
                LOBYTE(v76) = v85 == v77 || v77 == nullptr;
                if ( (_BYTE)v76 == 0 )
                  operator delete(v77, v76);
                *(_QWORD *)(a2 + 8) = v73;
                v62 = v87;
                v64 = v92;
                v63 = (__int64)v85;
                v67 = v91;
                *(_DWORD *)a2 = v83;
                v72 = *(_DWORD *)(a2 + 4);
              }
              else
              {
                v73 = *(_QWORD *)(a2 + 8);
              }
              v3 = v72 + 1;
              *(_DWORD *)(a2 + 4) = v3;
              if ( v73 != 0 )
              {
                v3 = *((_QWORD *)v62 + 6);
                v74 = 3LL * v72;
                *(_QWORD *)(v73 + 8 * v74) = v68;
                *(_QWORD *)(v73 + 8 * v74 + 8) = v71;
                *(_QWORD *)(v73 + 8 * v74 + 16) = v3;
              }
              ++v70;
            }
            while ( v70 != (__int64 *)v69 );
          }
          ++v66;
        }
        while ( v66 != (__int64 *)v65 );
      }
      v62 += 56;
    }
    while ( v62 != v64 );
    v62 = v94;
    if ( HIDWORD(v93) != 0 )
    {
      v81 = 56LL * HIDWORD(v93);
      v3 = 0;
      do
      {
        *(_QWORD *)&v62[v3 + 24] = 2;
        *(_QWORD *)&v62[v3] = 2;
        v3 += 56LL;
      }
      while ( v81 != v3 );
    }
  }
  HIDWORD(v93) = 0;
  LOBYTE(v3) = v95 == v62 || v62 == nullptr;
  if ( (_BYTE)v3 == 0 )
    operator delete(v62, v3);
  HIDWORD(v88) = 0;
  LOBYTE(v3) = &v90 == v89 || v89 == nullptr;
  if ( (_BYTE)v3 == 0 )
    operator delete(v89, v3);
}

// ===== 1401d6d30
__int64 __fastcall sub_1401D6D30(__int64 a1)
{
  __int64 result; // rax
  int v3; // ecx

  result = sub_1401D6E00();
  v3 = 2;
  if ( (_BYTE)result != 0 || (v3 = 1, *(_DWORD *)(a1 + 28) != 0) )
    *(_DWORD *)(a1 + 28) = v3;
  return result;
}

// ===== 140a04cb0
__int64 sub_140A04CB0()
{
  __int64 result; // rax
  LARGE_INTEGER PerformanceCount; // [rsp+28h] [rbp-10h] BYREF

  QueryPerformanceCounter(&PerformanceCount);
  result = (__int64)(float)((float)(PerformanceCount.QuadPart - qword_149AB1C78) * *(float *)&dword_14ABC3CA4);
  dword_149AB1C74 = result;
  return result;
}
