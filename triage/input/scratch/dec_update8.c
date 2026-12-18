
// ===== 140eeae10
void __fastcall sub_140EEAE10(unsigned int a1, __int64 a2, unsigned int a3)
{
  unsigned __int64 v6; // r12
  unsigned int v7; // r13d
  unsigned int v8; // ebx
  __int64 v9; // r14
  unsigned int v10; // eax
  __int64 v11; // r8
  int v12; // ecx
  __int64 v13; // r14
  __int16 v14; // dx
  unsigned __int64 v15; // r8
  __int16 v16; // r9
  bool v17; // r13
  __int64 v18; // r15
  unsigned __int64 v19; // r12
  unsigned int v20; // ebp
  __int64 v21; // rax
  __int64 v22; // rcx
  __int64 v23; // rsi
  unsigned __int64 v24; // rdi
  char v25; // cl
  __int64 v26; // rcx
  __int64 v27; // rax
  unsigned int v28; // [rsp+2Ch] [rbp-ECh] BYREF
  __int64 v29; // [rsp+30h] [rbp-E8h]
  __int64 v30; // [rsp+38h] [rbp-E0h] BYREF
  unsigned int v31; // [rsp+44h] [rbp-D4h]
  _DWORD v32[3]; // [rsp+50h] [rbp-C8h] BYREF
  unsigned int v33; // [rsp+5Ch] [rbp-BCh]
  char v34; // [rsp+60h] [rbp-B8h]

  if ( *(_DWORD *)(a2 + 88) == a3 )
    return;
  *(_QWORD *)(a2 + 32) = 0;
  *(_DWORD *)(a2 + 88) = a3;
  *(_DWORD *)(a2 + 92) = 0;
  if ( *(_DWORD *)(a2 + 20) == 0 )
  {
LABEL_20:
    sub_140EEB120(a1);
    return;
  }
  v6 = 0;
  v7 = 0;
  v8 = 0;
  do
  {
    v9 = *(_QWORD *)(*(_QWORD *)(a2 + 24) + 8 * v6);
    v10 = *(_DWORD *)(v9 + 28);
    if ( v10 >= 3 )
    {
      if ( v10 - 3 <= 3 )
      {
        v11 = v7;
        LOBYTE(v11) = v7 & 1;
        v8 = sub_140EE8A40(*(_QWORD *)(*(_QWORD *)(a2 + 24) + 8 * v6), a3, v11);
        v10 = *(_DWORD *)(v9 + 28);
      }
      if ( v10 - 7 >= 0xFFFFFFFE )
      {
        ++*(_DWORD *)(a2 + 92);
        v10 = *(_DWORD *)(v9 + 28);
      }
      if ( *(_BYTE *)(v9 + 64) != 0 || v10 == 7 )
      {
        if ( (v7 & 1) != 0 )
        {
          if ( v6 != 0 )
          {
            v14 = *(_WORD *)(v9 + 24);
            v15 = 1;
            do
            {
              v16 = *(_WORD *)(*(_QWORD *)(*(_QWORD *)(a2 + 24) + 8 * v15 - 8) + 24LL);
              v17 = v14 == v16;
              if ( v15 >= v6 )
                break;
              ++v15;
            }
            while ( v14 == v16 );
          }
          else
          {
            v17 = true;
          }
          LOBYTE(v7) = !v17;
        }
        v25 = v7;
        LOBYTE(v7) = 1;
        if ( (v25 & 1) == 0 )
        {
          *(_QWORD *)(a2 + 32) = v9;
          if ( v6 != 0 )
          {
            v26 = 0;
            do
            {
              v27 = *(_QWORD *)(a2 + 24);
              v29 = v26;
              sub_1414F3840(*(_QWORD *)(v27 + 8 * v26), 0);
              v26 = v29 + 1;
            }
            while ( v6 != v29 + 1 );
            v10 = *(_DWORD *)(v9 + 28);
          }
        }
      }
      else if ( v10 - 4 <= 2 )
      {
        v7 = (unsigned __int8)v7;
        if ( v10 != 4 )
          v7 = 1;
      }
      if ( v10 <= 6 )
      {
        v12 = 70;
        if ( _bittest(&v12, (unsigned __int8)v10) )
        {
          v30 = v9;
          sub_1411FC3C0(1184LL * ((dword_14AB7A314 & 1) == 0) + 0x14AB77EB0LL, v32, &v30);
          if ( v34 == 1 )
            *(_QWORD *)(*(_QWORD *)v32 + 144LL * (v33 >> 4) + 8LL * (v33 & 0xF) + 16) = v9;
        }
      }
    }
    ++v6;
  }
  while ( v6 < *(unsigned int *)(a2 + 20) );
  v13 = *(_QWORD *)(a2 + 32);
  if ( v13 == 0 )
  {
    if ( (v7 & 1) != 0 )
      return;
    goto LABEL_20;
  }
  *(_QWORD *)v32 = 32;
  sub_1452467C0(*(unsigned int *)(*(_QWORD *)(v13 + 16) + 4LL), *(_QWORD *)(*(_QWORD *)(v13 + 16) + 8LL), v32);
  if ( v32[1] != 0 )
  {
    v18 = 4LL * v32[1];
    v19 = 0;
    while ( 1 )
    {
      v20 = v32[v19 / 4 + 2];
      v28 = v20;
      sub_145091FF0(&dword_14AB77E80, &v30, &v28);
      v13 = *(_QWORD *)(a2 + 32);
      v21 = 120LL * (v31 & 0xF);
      v22 = v30 + 1936LL * (v31 >> 4);
      if ( *(_QWORD *)(v21 + v22 + 56) != v13 )
        break;
      v19 += 4LL;
      if ( v18 == v19 )
        goto LABEL_33;
    }
    if ( *(_DWORD *)(v21 + v22 + 112) != a3 )
      sub_140EEAE10(v20, v21 + v22 + 24, a3);
  }
  else
  {
LABEL_33:
    LOBYTE(v8) = (v8 ^ 1) & 1;
    sub_1441CBF80(v13, v8);
    if ( (unsigned int)(*(_DWORD *)(*(_QWORD *)(a2 + 32) + 28LL) - 7) <= 1 && v32[1] != 0 )
    {
      v23 = 4LL * v32[1];
      v24 = 0;
      do
      {
        sub_140EEB120((unsigned int)v32[v24 / 4 + 2]);
        v24 += 4LL;
      }
      while ( v23 != v24 );
    }
  }
}

// ===== 140ee8a40
__int64 __fastcall sub_140EE8A40(__int64 a1, __int64 a2, char a3)
{
  unsigned int v5; // edi
  int v6; // eax
  bool v7; // dl
  unsigned int v8; // edi
  __int64 v10; // rdx

  v5 = *(_DWORD *)(a1 + 28) - 7;
  sub_140EE8AB0();
  v6 = *(_DWORD *)(a1 + 28);
  if ( (unsigned int)(v6 - 5) < 2 && v5 < 0xFFFFFFFE )
  {
    v10 = 0;
    v8 = 0;
LABEL_6:
    sub_1441CC180(a1, v10);
    return v8;
  }
  v7 = v5 < 0xFFFFFFFE;
  v8 = 0;
  if ( (v7 | (unsigned __int8)(a3 | ((unsigned int)(v6 - 5) < 2))) == 0 )
  {
    LOBYTE(v8) = v6 == 7;
    v10 = 2 - v8;
    goto LABEL_6;
  }
  return v8;
}

// ===== 140ee8b40
void __fastcall sub_140EE8B40(__int64 a1, __int64 a2)
{
  _BYTE *v3; // rcx
  int v4; // eax
  int v5; // ecx
  __int64 v6; // [rsp+28h] [rbp-30h] BYREF
  unsigned int v7; // [rsp+34h] [rbp-24h]
  char v8; // [rsp+38h] [rbp-20h]
  _QWORD v9[3]; // [rsp+40h] [rbp-18h] BYREF

  if ( *(_BYTE *)(a1 + 64) != 0 || *(_DWORD *)(a1 + 28) == 7 )
  {
    LOBYTE(a2) = 1;
    sub_1441CBF80(a1, a2);
  }
  v3 = *(_BYTE **)(a1 + 8);
  if ( v3[8] == 0 && (*(unsigned __int8 (__fastcall **)(_BYTE *))(*(_QWORD *)v3 + 40LL))(v3) == 0 )
  {
    if ( (unsigned int)(v4 = *(_DWORD *)(a1 + 28)) <= 6 && (v5 = 70, _bittest(&v5, (unsigned __int8)v4))
      || (unsigned int)(v4 - 7) <= 1 )
    {
      v9[0] = a1;
      sub_1411FC3C0(1184LL * ((dword_14AB7A314 & 1) == 0) + 0x14AB77EB0LL, &v6, v9);
      if ( v8 == 1 )
        *(_QWORD *)(v6 + 144LL * (v7 >> 4) + 8LL * (v7 & 0xF) + 16) = a1;
    }
  }
}

// ===== 1441c9850
__int64 __fastcall sub_1441C9850(__int64 a1)
{
  unsigned __int8 v2; // al
  int v3; // ebp
  int v4; // ecx
  __int64 v5; // r14
  unsigned __int64 v6; // r15
  char v7; // al
  int v8; // ebx
  int v9; // edi

  sub_140004B40((__int64)&unk_14AB77B98);
  if ( a1 != 0 )
  {
    v2 = sub_1454579F0(a1);
    if ( word_146CECE44 != 0 )
    {
      v3 = v2;
      v4 = 61440;
      v5 = 4;
      v6 = 0;
      v7 = 0;
      do
      {
        v8 = *(_DWORD *)((char *)off_146CECE28 + v5);
        v9 = v8 & 0xF000;
        if ( v9 == v4 )
        {
          if ( (v7 & 1) == 0 )
          {
            v7 = 0;
            v9 = v4;
            goto LABEL_11;
          }
          v9 = v4;
        }
        else if ( (*(unsigned __int8 (__fastcall **)(__int64, _QWORD))(*(_QWORD *)a1 + 24LL))(a1, v8 & 0xF000) == 0 )
        {
          v7 = 0;
          goto LABEL_11;
        }
        sub_1441C9910(v3 | (v8 << 8));
        v7 = 1;
LABEL_11:
        ++v6;
        v5 += 12;
        v4 = v9;
      }
      while ( v6 < (unsigned __int16)word_146CECE44 );
    }
  }
  return sub_144D9DAB0(&unk_14AB77B98);
}

// ===== 140ee8ab0
void __fastcall sub_140EE8AB0(__int64 a1, unsigned int a2)
{
  int v4; // eax

  if ( *(_BYTE *)(a1 + 65) != 1 )
    return;
  sub_140EE8E30(a1);
  v4 = *(_DWORD *)(a1 + 28);
  if ( (unsigned int)(v4 - 7) <= 1 )
  {
    sub_140EE8DE0(a1);
    goto LABEL_7;
  }
  switch ( v4 )
  {
    case 1:
      sub_145721630(a1);
      goto LABEL_7;
    case 2:
      goto LABEL_12;
    case 3:
      if ( (unsigned __int8)sub_140EEAAE0(
                              *(unsigned int *)(*(_QWORD *)(a1 + 16) + 4LL),
                              *(_QWORD *)(*(_QWORD *)(a1 + 16) + 8LL)) != 0 )
LABEL_12:
        sub_1401D69C0(a1);
LABEL_7:
      if ( (unsigned int)(*(_DWORD *)(a1 + 28) - 4) <= 2 )
        (*(void (__fastcall **)(__int64, int *, _QWORD))(*(_QWORD *)a1 + 32LL))(a1, &dword_14AB77E80, a2);
      *(_DWORD *)(a1 + 32) = a2;
      break;
    default:
      goto LABEL_7;
  }
}

// ===== 140ee8e70
__int64 __fastcall sub_140EE8E70(_QWORD *a1)
{
  __int64 result; // rax

  result = (unsigned int)dword_149AB14C0;
  *a1 = (unsigned int)dword_149AB14C0;
  return result;
}
