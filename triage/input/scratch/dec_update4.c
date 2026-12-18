
// ===== 141405320
void __fastcall sub_141405320(__int64 a1)
{
  __int64 v2; // rbx
  __int64 v3; // rdi
  __int64 v4; // r14
  __int64 v5; // rcx
  unsigned __int64 v6; // rdx
  __int64 v7; // [rsp+28h] [rbp-150h] BYREF
  _BYTE *v8; // [rsp+30h] [rbp-148h]
  _BYTE v9[320]; // [rsp+38h] [rbp-140h] BYREF

  if ( *(_DWORD *)(a1 + 4) != 0 )
  {
    v2 = *(_QWORD *)(a1 + 8);
    v3 = 8LL * *(unsigned int *)(a1 + 4);
    v4 = 0;
    do
    {
      v5 = *(_QWORD *)(v2 + v4);
      if ( v5 != 0 )
        (*(void (__fastcall **)(__int64, __int64))(*(_QWORD *)v5 + 24LL))(v5, 1);
      v4 += 8;
    }
    while ( v3 != v4 );
  }
  *(_DWORD *)(a1 + 4) = 0;
  *(_DWORD *)(a1 + 28) = 0;
  v8 = v9;
  v7 = 12;
  sub_141405AF0(*(unsigned int *)(a1 + 296), &v7);
  sub_141405470(a1, &v7);
  sub_1401D67C0(a1);
  HIDWORD(v7) = 0;
  if ( v9 != v8 && v8 != nullptr )
    operator delete(v8, v6);
}

// ===== 141509c50
__int64 __fastcall sub_141509C50(unsigned int a1, __int64 a2)
{
  __int64 v3; // rbx
  __int64 v4; // rdi
  __int64 result; // rax

  if ( a1 != 0 )
  {
    v3 = 0;
    v4 = 8LL * a1;
    do
    {
      result = sub_1401D6990(*(_QWORD *)(a2 + v3), 0);
      v3 += 8;
    }
    while ( v4 != v3 );
  }
  return result;
}

// ===== 141406240
__int64 __fastcall sub_141406240(int a1, __int64 a2)
{
  unsigned int v3; // edi
  unsigned int v4; // ebp
  __int64 v5; // rbx
  __int64 result; // rax
  __int64 v7; // rcx
  __int64 v8; // rbx
  __int64 v9; // rcx

  v3 = 16 * a1;
  if ( 16 * a1 != 0 )
  {
    v4 = 0;
    while ( __OFSUB__(0, *(_BYTE *)((v4 & 0xF) + a2 + 1936LL * (v4 >> 4))) )
    {
      if ( v3 == ++v4 )
      {
        v4 = 16 * a1;
        break;
      }
    }
  }
  else
  {
    v4 = 0;
  }
  v5 = 1936LL * (a1 & 0xFFFFFFF);
  result = 1936LL * (v4 >> 4);
  v7 = 120 * (v4 & 0xF);
  if ( result + v7 == v5 )
    return result;
  v8 = v5 + 16;
  v9 = result + v7 + 16;
  do
  {
    sub_141406340(a2 + 8 + v9);
    result = v3;
    if ( v4 != v3 )
    {
      for ( result = v4 + 1; (unsigned int)result < v3; result = (unsigned int)(result + 1) )
      {
        if ( !__OFSUB__(0, *(_BYTE *)((result & 0xF) + a2 + 1936LL * ((unsigned int)result >> 4))) )
          goto LABEL_11;
LABEL_10:
        ;
      }
      if ( (_DWORD)result != v3 )
        goto LABEL_10;
      result = v3;
    }
LABEL_11:
    v4 = result;
    v9 = 1936LL * ((unsigned int)result >> 4) + 120 * (unsigned int)(result & 0xF) + 16;
  }
  while ( v9 != v8 );
  return result;
}

// ===== 1401d63c0
__int64 __fastcall sub_1401D63C0(__int64 a1, _QWORD *a2, _QWORD *a3)
{
  __int64 v3; // r12
  __int64 v5; // r12
  __int64 v6; // rbp
  __int64 v7; // r13
  __int64 v8; // rbx
  __int64 v9; // rcx
  int v10; // edx
  char v11; // r14
  __int64 v12; // r15
  __int64 v13; // rbx
  __int64 result; // rax
  __int64 v15; // rsi
  __int64 v16; // rbx
  __int64 v17; // rsi
  __int64 v18; // r14
  unsigned __int16 *v19; // r13
  unsigned __int16 *v20; // rbp
  __int64 v21; // rdx
  int v22; // r8d
  __int64 v23; // r15
  _QWORD *v24; // rcx
  __int64 v25; // r8
  __int64 v26; // r8
  _QWORD *v27; // r12
  __int64 v28; // rcx
  _QWORD *v29; // rdx
  __int64 v30; // r9
  __int64 v31; // r10
  _QWORD *v32; // r15
  unsigned int v33; // edx
  __int16 v34; // [rsp+24h] [rbp-54h] BYREF
  char v35; // [rsp+26h] [rbp-52h]
  char v36; // [rsp+27h] [rbp-51h]
  _QWORD *v37; // [rsp+28h] [rbp-50h]
  __int64 v38; // [rsp+30h] [rbp-48h]

  v3 = *(unsigned int *)(a1 + 4);
  v37 = a3;
  v38 = a1;
  if ( v3 != 0 )
  {
    v5 = 2 * v3;
    v6 = 0;
    v7 = *(_QWORD *)(v38 + 8);
    do
    {
      v8 = *(unsigned __int16 *)(v7 + v6);
      v9 = *(unsigned __int16 *)(v7 + v6) >> 5;
      v10 = *(_DWORD *)(*a2 + 4 * v9);
      if ( !_bittest(&v10, (unsigned __int8)v8) )
      {
        v11 = BYTE1(dword_14AB7A314);
        *(_DWORD *)(*a2 + 4 * v9) = (1 << v8) | v10;
        v12 = qword_14AB77BD8;
        sub_1401D6660(qword_14AB77BD8 + 352 * v8, (unsigned int)dword_14AB7A310);
        if ( (*(_BYTE *)(v12 + 352 * v8 + 344) & 2) != 0 )
        {
          v34 = v8;
          v35 = v11;
          v36 = 0;
          sub_145091E40(&unk_14AB77B90, &v34);
        }
      }
      v6 += 2;
    }
    while ( v5 != v6 );
  }
  v13 = v38;
  result = *(unsigned int *)(v38 + 52);
  if ( *(_DWORD *)(v38 + 52) != 0 )
  {
    v19 = *(unsigned __int16 **)(v38 + 56);
    v20 = &v19[result];
    do
    {
      result = *v19;
      v21 = *v19 >> 5;
      v22 = *(_DWORD *)(*v37 + 4 * v21);
      if ( !_bittest(&v22, (unsigned __int8)result) )
      {
        *(_DWORD *)(*v37 + 4 * v21) = v22 | (1 << result);
        v23 = qword_14AB77C60 + (unsigned int)(48 * result);
        result = sub_1401D6D30(v23, (unsigned int)dword_14AB7A310);
        if ( (_BYTE)result != 0 )
        {
          v24 = qword_14AB787F8;
          result = (unsigned int)dword_14AB787F4;
          if ( dword_14AB787F4 != 0 )
          {
            v25 = 0;
            while ( *(_QWORD *)((char *)qword_14AB787F8 + v25) != v23 )
            {
              v25 += 8;
              if ( 8LL * (unsigned int)dword_14AB787F4 == v25 )
                goto LABEL_19;
            }
          }
          else
          {
LABEL_19:
            if ( dword_14AB787F4 == dword_14AB787F0 )
            {
              v33 = (unsigned int)dword_14AB787F4 >> 1;
              if ( (unsigned int)dword_14AB787F4 < 2 )
                v33 = 1;
              sub_145761EB0(&dword_14AB787F0, dword_14AB787F4 + v33);
              v24 = qword_14AB787F8;
              result = (unsigned int)dword_14AB787F4;
            }
            dword_14AB787F4 = result + 1;
            v24[result] = v23;
            result = (__int64)qword_14AB78808;
            v26 = (unsigned int)dword_14AB78804;
            v27 = qword_14AB78808;
            if ( dword_14AB78804 != 0 )
            {
              v28 = 8LL * (unsigned int)dword_14AB78804;
              v29 = qword_14AB78808;
              while ( *v29 != v23 )
              {
                ++v29;
                v28 -= 8;
                if ( v28 == 0 )
                  goto LABEL_32;
              }
              if ( v28 == 8 )
              {
                v27 = v29;
              }
              else
              {
                v30 = 8;
                v27 = v29;
                do
                {
                  v31 = v29[(unsigned __int64)v30 / 8];
                  if ( v31 != v23 )
                    *v27++ = v31;
                  v30 += 8;
                }
                while ( v28 != v30 );
              }
            }
            v32 = (_QWORD *)(result + 8 * v26);
            if ( v27 != v32 )
            {
              result = (__int64)memmove(v27, v32, (_BYTE *)qword_14AB78808 + 8 * v26 - (_BYTE *)v32);
              dword_14AB78804 -= (unsigned __int64)((char *)v32 - (char *)v27) >> 3;
            }
          }
        }
      }
LABEL_32:
      ++v19;
    }
    while ( v19 != v20 );
  }
  v15 = *(unsigned int *)(v13 + 100);
  if ( *(_DWORD *)(v13 + 100) != 0 )
  {
    v16 = *(_QWORD *)(v13 + 104);
    v17 = 2 * v15;
    v18 = 0;
    do
    {
      result = sub_1401D63C0(qword_14AB7A0A8 + 152LL * *(unsigned __int16 *)(v16 + v18), a2, v37);
      v18 += 2;
    }
    while ( v17 != v18 );
  }
  return result;
}

// ===== 141621dc0
char *__fastcall sub_141621DC0(__int64 a1)
{
  unsigned int v1; // edi
  char *result; // rax
  unsigned __int64 v4; // rdx
  void *v5; // rcx
  __int64 v6; // rcx
  char *v7; // rdi
  char *v8; // rdi

  v1 = *(_DWORD *)(a1 + 28);
  result = (char *)sub_140006170(v1);
  if ( (_BYTE)result == 0 )
  {
    if ( v1 <= 0x3F )
    {
      if ( *(_DWORD *)(a1 + 24) >= 0x40u )
      {
        result = *(char **)(a1 + 32);
      }
      else
      {
        result = (char *)sub_144D9C140(4, 768);
        if ( *(_DWORD *)(a1 + 28) != 0 )
        {
          v7 = result;
          memcpy(result, *(const void **)(a1 + 32), 12LL * *(unsigned int *)(a1 + 28));
          result = v7;
        }
        v5 = *(void **)(a1 + 32);
        if ( v5 != nullptr )
        {
          v8 = result;
          operator delete(v5, v4);
          result = v8;
        }
        *(_QWORD *)(a1 + 32) = result;
        *(_DWORD *)(a1 + 24) = 64;
        v1 = *(_DWORD *)(a1 + 28);
        if ( v1 == 64 )
          goto LABEL_12;
      }
      if ( result != nullptr )
      {
        v6 = 12LL * v1;
        do
        {
          *(_QWORD *)&result[v6] = 15728895;
          *(_DWORD *)&result[v6 + 8] = 0;
          v6 += 12;
        }
        while ( v6 != 768 );
      }
    }
LABEL_12:
    *(_DWORD *)(a1 + 28) = 64;
  }
  return result;
}

// ===== 141abcf90
__int64 __fastcall sub_141ABCF90(unsigned __int64 **a1)
{
  unsigned __int64 *v1; // rax
  unsigned __int64 v3; // rcx
  char *v4; // r8
  __int64 result; // rax
  _QWORD v6[2]; // [rsp+28h] [rbp-10h] BYREF

  v1 = *a1;
  v3 = **a1;
  v4 = (char *)ymmword_14ABCE178 + 0x1FFFFF;
  v6[0] = v3;
  if ( (unsigned __int64)ymmword_14ABCE178 <= v3
    && (unsigned __int64)ymmword_14ABCE178 + 0x1FFFFF >= v3
    && (unsigned __int64)v6 >= qword_14ABCE1E8
    && (unsigned __int64)v6 - qword_14ABCE1E8 < 0x1000000 )
  {
    *(_BYTE *)(*((_QWORD *)&xmmword_14ABCE1F0 + 1) + (((unsigned __int64)v6 - qword_14ABCE1E8) >> 9)) = 1;
    v3 = v6[0];
    v1 = *a1;
  }
  LOBYTE(v4) = *((_DWORD *)v1 + 4) != 0;
  result = (unsigned __int8)sub_141ABD030(v3 + 8, *((unsigned int *)v1 + 2), v4);
  *a1[1] = (unsigned __int8)result;
  return result;
}

// ===== 140008e00
__int64 __fastcall sub_140008E00(__int64 a1)
{
  return sub_144DB8410(a1 + 704);
}
