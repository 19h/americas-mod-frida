// local variable allocation has failed, the output may be wrong!
__int64 __fastcall sub_14553C1D0(unsigned int a1, __int64 a2)
{
  __int128 v2; // xmm6
  __int128 v3; // xmm7
  __int128 v4; // xmm8
  __int128 v5; // xmm9
  __m128i v6; // xmm6
  __int64 v7; // rax
  unsigned int *v8; // rbx
  unsigned int v9; // ebp
  unsigned int v10; // esi
  __m128i v11; // xmm7
  __int64 v12; // r12
  char *v13; // r14
  unsigned int k; // eax
  __int64 v15; // r8
  __m128i v16; // xmm0
  char *v17; // rcx
  __m128i v18; // xmm1
  __m128i v25; // xmm0
  unsigned int v26; // r8d
  int v27; // edx
  __int64 v28; // rdx
  __int128 v29; // rdx OVERLAPPED
  char *v30; // rax
  unsigned __int64 v31; // r15
  unsigned __int64 v32; // r8
  unsigned __int64 i; // rdx
  char *v34; // rcx
  char *v35; // rax
  __int64 v36; // r10
  char *v37; // r9
  unsigned int v38; // r8d
  __int64 v39; // r10
  __int64 j; // r12
  __m128i v41; // xmm0
  unsigned int v42; // r15d
  __int64 v43; // rdx
  unsigned int v44; // eax
  int v45; // eax
  int v46; // ecx
  unsigned int v47; // eax
  _OWORD *v48; // r10
  unsigned int v49; // r13d
  __int64 v50; // rax
  __int64 v51; // rdx
  __int64 v52; // rcx
  __int64 v53; // rcx
  __int64 *ThreadLocalStoragePointer; // rdx
  __int64 v55; // rax
  int v56; // ebp
  unsigned int v57; // ebx
  char v58; // r14
  unsigned int v59; // eax
  unsigned int v60; // ecx
  __int64 v61; // rdi
  __int64 v62; // rdx
  _QWORD *v63; // rcx
  __int64 v64; // rax
  _QWORD *v65; // rdx
  __int64 v66; // rcx
  _QWORD *v67; // rdx
  __int64 v68; // rcx
  unsigned int v69; // eax
  __m128i v70; // xmm9
  __int64 v71; // r12
  char *v72; // r14
  unsigned int ii; // eax
  __int64 v74; // r8
  __m128i v75; // xmm0
  __int64 v76; // rcx
  __m128i v77; // xmm1
  __int32 v78; // r8d
  __int64 v80; // r8
  __m128i v81; // xmm0
  unsigned int v82; // r8d
  int v83; // edx
  __int64 v84; // rdx
  __int128 v85; // rdx OVERLAPPED
  unsigned __int64 v86; // rbp
  unsigned __int64 v87; // r15
  __int64 v88; // rax
  unsigned __int64 m; // rdx
  __int64 v90; // rcx
  char *v91; // rcx
  char *v92; // rax
  __int64 v93; // r10
  __int64 v94; // r9
  unsigned int v95; // r8d
  __int64 n; // r10
  __int64 v97; // r12
  __m128i v98; // xmm0
  unsigned int v99; // r15d
  unsigned int v100; // r12d
  unsigned int v101; // r8d
  unsigned int v102; // edi
  unsigned int v103; // eax
  char v104; // dl
  __int16 v105; // cx
  __int64 v106; // r12
  char *v107; // rax
  unsigned int jj; // eax
  __int64 v109; // rdx
  __int64 v110; // rcx
  __int64 v111; // rax
  __int16 v113; // [rsp+20h] [rbp-28E8h] BYREF
  char v114; // [rsp+22h] [rbp-28E6h]
  char v115; // [rsp+23h] [rbp-28E5h]
  unsigned int v116; // [rsp+24h] [rbp-28E4h]
  __int64 *v117; // [rsp+28h] [rbp-28E0h]
  __int64 v118; // [rsp+30h] [rbp-28D8h]
  unsigned int *v119; // [rsp+38h] [rbp-28D0h]
  unsigned int v120; // [rsp+44h] [rbp-28C4h]
  __int64 v121; // [rsp+48h] [rbp-28C0h]
  char *v122; // [rsp+50h] [rbp-28B8h]
  int v123; // [rsp+5Ch] [rbp-28ACh] BYREF
  __int64 v124; // [rsp+60h] [rbp-28A8h] BYREF
  char *v125; // [rsp+70h] [rbp-2898h]
  _OWORD v126[648]; // [rsp+80h] [rbp-2888h] BYREF

  v126[643] = v5;
  v126[642] = v4;
  v126[641] = v3;
  v126[640] = v2;
  v6 = _mm_set1_epi8(128);
  v125 = (char *)v126;
  v124 = 128;
  v126[0] = v6;
  v126[5] = v6;
  v126[10] = v6;
  v126[15] = v6;
  v126[20] = v6;
  v126[25] = v6;
  v126[30] = v6;
  v126[35] = v6;
  v126[40] = v6;
  v126[45] = v6;
  v126[50] = v6;
  v126[55] = v6;
  v126[60] = v6;
  v126[65] = v6;
  v126[70] = v6;
  v126[75] = v6;
  v126[80] = v6;
  v126[85] = v6;
  v126[90] = v6;
  v126[95] = v6;
  v126[100] = v6;
  v126[105] = v6;
  v126[110] = v6;
  v126[115] = v6;
  v126[120] = v6;
  v126[125] = v6;
  v126[130] = v6;
  v126[135] = v6;
  v126[140] = v6;
  v126[145] = v6;
  v126[150] = v6;
  v126[155] = v6;
  v126[160] = v6;
  v126[165] = v6;
  v126[170] = v6;
  v126[175] = v6;
  v126[180] = v6;
  v126[185] = v6;
  v126[190] = v6;
  v126[195] = v6;
  v126[200] = v6;
  v126[205] = v6;
  v126[210] = v6;
  v126[215] = v6;
  v126[220] = v6;
  v126[225] = v6;
  v126[230] = v6;
  v126[235] = v6;
  v126[240] = v6;
  v126[245] = v6;
  v126[250] = v6;
  v126[255] = v6;
  v126[260] = v6;
  v126[265] = v6;
  v126[270] = v6;
  v126[275] = v6;
  v126[280] = v6;
  v126[285] = v6;
  v126[290] = v6;
  v126[295] = v6;
  v126[300] = v6;
  v126[305] = v6;
  v126[310] = v6;
  v126[315] = v6;
  v126[320] = v6;
  v126[325] = v6;
  v126[330] = v6;
  v126[335] = v6;
  v126[340] = v6;
  v126[345] = v6;
  v126[350] = v6;
  v126[355] = v6;
  v126[360] = v6;
  v126[365] = v6;
  v126[370] = v6;
  v126[375] = v6;
  v126[380] = v6;
  v126[385] = v6;
  v126[390] = v6;
  v126[395] = v6;
  v126[400] = v6;
  v126[405] = v6;
  v126[410] = v6;
  v126[415] = v6;
  v126[420] = v6;
  v126[425] = v6;
  v126[430] = v6;
  v126[435] = v6;
  v126[440] = v6;
  v126[445] = v6;
  v126[450] = v6;
  v126[455] = v6;
  v126[460] = v6;
  v126[465] = v6;
  v126[470] = v6;
  v126[475] = v6;
  v126[480] = v6;
  v126[485] = v6;
  v126[490] = v6;
  v126[495] = v6;
  v126[500] = v6;
  v126[505] = v6;
  v126[510] = v6;
  v126[515] = v6;
  v126[520] = v6;
  v126[525] = v6;
  v126[530] = v6;
  v126[535] = v6;
  v126[540] = v6;
  v126[545] = v6;
  v126[550] = v6;
  v126[555] = v6;
  v126[560] = v6;
  v126[565] = v6;
  v126[570] = v6;
  v126[575] = v6;
  v126[580] = v6;
  v126[585] = v6;
  v126[590] = v6;
  v126[595] = v6;
  v126[600] = v6;
  v126[605] = v6;
  v126[610] = v6;
  v126[615] = v6;
  v126[620] = v6;
  v126[625] = v6;
  v126[630] = v6;
  v126[635] = v6;
  if ( a1 != 0 )
  {
    v117 = (__int64 *)(a2 + 176LL * a1);
    do
    {
      v7 = *(unsigned int *)(a2 + 36);
      v118 = a2;
      if ( v7 != 0 )
      {
        v8 = *(unsigned int **)(v118 + 40);
        v119 = &v8[v7];
        do
        {
          v9 = *v8;
          sub_140B1B050((__int64)&unk_14AB77B90, (__int64)&v113, *v8);
          if ( v114 == 0 || v113 == 0 )
          {
            v10 = v9;
            LOBYTE(v10) = v9 & 0x7F;
            v11 = _mm_broadcastb_epi8((__m128i)v10);
            while ( 1 )
            {
              v12 = (unsigned int)v124;
              v13 = v125;
              if ( (_DWORD)v124 != 0 )
                break;
              v27 = 0;
LABEL_16:
              v28 = (unsigned int)(2 * v27);
              if ( (unsigned int)v28 < 0x11 )
                v28 = 16;
              v29 = (unsigned __int64)(100 * v28 + 86);
              *(__int128 *)((char *)&v29 - 8) = 0x2F149902F149903uLL;
              *((_QWORD *)&v29 + 1) = (((v29 * (unsigned __int128)0x2F149902F149903uLL) >> 64) - 1)
                                    | ((unsigned __int64)(((v29 * (unsigned __int128)0x2F149902F149903uLL) >> 64) - 1) >> 1);
              *((_QWORD *)&v29 + 1) |= (*((_QWORD *)&v29 + 1) >> 2)
                                     | ((*((_QWORD *)&v29 + 1) | (*((_QWORD *)&v29 + 1) >> 2)) >> 4);
              *((_QWORD *)&v29 + 1) |= (*((_QWORD *)&v29 + 1) >> 8)
                                     | ((*((_QWORD *)&v29 + 1) | (*((_QWORD *)&v29 + 1) >> 8)) >> 16);
              v30 = (char *)v126;
              v31 = (unsigned __int64)(*((_QWORD *)&v29 + 1) + 1LL) >> 4;
              if ( *((_QWORD *)&v29 + 1) >= 0x80Fu )
                v30 = (char *)sub_144D9C140(16, 80 * v31);
              v125 = v30;
              LODWORD(v124) = v31;
              v32 = 0;
              i = 80 * v31;
              v34 = &v13[80 * v12];
              do
              {
                *(__m128i *)&v30[v32] = v6;
                v32 += 80LL;
              }
              while ( i != v32 );
              v35 = v13;
              if ( v12 != 0 )
              {
                do
                {
                  for ( i = 0; i != 16; ++i )
                  {
                    if ( !__OFSUB__(0, v35[i]) )
                    {
                      v38 = *(_DWORD *)&v35[4 * i + 16];
                      LODWORD(v39) = (v124 - 1) & (v38 >> 7);
                      for ( j = (unsigned int)(80 * v39); ; j = 80 * v39 )
                      {
                        v41 = _mm_sign_epi8(*(__m128i *)&v125[j], *(__m128i *)&v125[j]);
                        v42 = _mm_movemask_epi8(v41);
                        if ( v42 != 0 )
                          break;
                        v39 = ((_DWORD)v124 - 1) & (unsigned int)(v39 + 1);
                      }
                      v36 = __tzcnt(v42);
                      v37 = &v125[j];
                      v37[v36] = v38 & 0x7F;
                      *(_DWORD *)&v37[4 * v36 + 16] = *(_DWORD *)&v35[4 * i + 16];
                      v35[i] = 0x80;
                    }
                  }
                  v35 += 80;
                }
                while ( v35 != v34 );
              }
              if ( v126 != (_OWORD *)v13 && v13 != nullptr )
                operator delete(v13, i);
            }
            for ( k = (v9 >> 7) & (v124 - 1); ; k = (v124 - 1) & (k + 1) )
            {
              v15 = 80LL * k;
              v16 = *(__m128i *)&v125[v15];
              v17 = &v125[v15];
              v18 = _mm_cmpeq_epi8(v16, v11);
              _R8D = _mm_movemask_epi8(v18);
              if ( _R8D != 0 )
              {
                _R8D = (unsigned __int16)_R8D;
                while ( *(_DWORD *)&v17[4 * __tzcnt(_R8D) + 16] != v9 )
                {
                  __asm { blsr    r8d, r8d }
                  if ( _ZF )
                    goto LABEL_14;
                }
                goto LABEL_36;
              }
LABEL_14:
              v25 = _mm_sign_epi8(v16, v16);
              v26 = _mm_movemask_epi8(v25);
              if ( v26 != 0 )
                break;
            }
            v27 = HIDWORD(v124);
            if ( HIDWORD(v124) == 1392 * (int)v124 / 0x64u )
              goto LABEL_16;
            v43 = __tzcnt(v26);
            v17[v43] = v10;
            ++HIDWORD(v124);
            v44 = v43 | (16 * k);
            if ( v44 != 16 * (_DWORD)v124 )
            {
              while ( __OFSUB__(0, v125[80 * (v44 >> 4) + (v44 & 0xF)]) )
              {
                if ( 16 * (_DWORD)v124 == ++v44 )
                {
                  v44 = 16 * v124;
                  break;
                }
              }
            }
            *(_DWORD *)&v125[80 * (v44 >> 4) + 16 + 4 * (v44 & 0xF)] = v9;
          }
LABEL_36:
          ++v8;
        }
        while ( v8 != v119 );
      }
      a2 = v118 + 176;
    }
    while ( (__int64 *)(v118 + 176) != v117 );
  }
  v45 = dword_14AB77BD4 - 1;
  if ( dword_14AB77BD4 == 0 )
    v45 = 0;
  v46 = HIDWORD(v124);
  v47 = HIDWORD(v124) + v45 + 1;
  if ( dword_14AB77BD0 < v47 )
  {
    sub_141A170C0(v47);
    v46 = HIDWORD(v124);
  }
  if ( 1392 * dword_14AB77BC0 / 0x64u < dword_14AB77BC4 + v46 )
    sub_141A17E80();
  if ( dword_14AB77BD4 == 0 )
  {
    v113 = 0;
    v123 = 0;
    v114 = BYTE1(dword_14AB7A314);
    v115 = 0;
    sub_141A18020(&v123, &v113);
  }
  v48 = v125;
  if ( 16 * (_DWORD)v124 != 0 )
  {
    v49 = 0;
    while ( __OFSUB__(0, v125[80 * (v49 >> 4) + (v49 & 0xF)]) )
    {
      if ( 16 * (_DWORD)v124 == ++v49 )
      {
        v49 = 16 * v124;
        break;
      }
    }
  }
  else
  {
    v49 = 0;
  }
  v50 = (unsigned int)(16 * v124);
  v51 = v49 & 0xF;
  v52 = 80LL * (v49 >> 4);
  if ( v52 + 4 * v51 != 5 * v50 )
  {
    v53 = v52 + 4 * v51 + 16;
    ThreadLocalStoragePointer = (__int64 *)NtCurrentTeb()->ThreadLocalStoragePointer;
    v121 = 5 * v50 + 16;
    v55 = *ThreadLocalStoragePointer;
    v116 = 16 * v124;
    v122 = v125;
    v117 = (__int64 *)(v55 + 5192);
    do
    {
      v56 = dword_14AB77BD4;
      v57 = *(_DWORD *)((char *)v48 + v53);
      v58 = BYTE1(dword_14AB7A314);
      v59 = dword_14AB77BD4;
      if ( dword_14AB77BD4 == dword_14AB77BD0 )
      {
        v60 = (unsigned int)dword_14AB77BD4 >> 1;
        if ( (unsigned int)dword_14AB77BD4 < 2 )
          v60 = 1;
        sub_141A170C0(dword_14AB77BD4 + v60);
        v59 = dword_14AB77BD4;
      }
      dword_14AB77BD4 = v59 + 1;
      if ( qword_14AB77BD8 != 0 )
      {
        v61 = 352LL * v59 + qword_14AB77BD8;
        *(_QWORD *)(v61 + 8) = v61 + 16;
        *(_QWORD *)v61 = 1;
        *(_QWORD *)(v61 + 32) = v61 + 40;
        *(_QWORD *)(v61 + 24) = 1;
        *(_QWORD *)(v61 + 56) = v61 + 64;
        *(_QWORD *)(v61 + 48) = 2;
        *(_QWORD *)(v61 + 136) = v61 + 144;
        *(_QWORD *)(v61 + 128) = 2;
        *(_QWORD *)(v61 + 216) = v61 + 224;
        *(_QWORD *)(v61 + 208) = 1;
        *(__int128 *)(v61 + 272) = xmmword_14617ACA0;
        *(_DWORD *)(v61 + 288) = 1;
        *(_DWORD *)(v61 + 292) = 0;
        sub_141A16F80(v61 + 208, 1u);
        *(_DWORD *)(v61 + 296) = v57;
        *(_WORD *)(v61 + 300) = v56;
        *(_BYTE *)(v61 + 302) = v58;
        *(_BYTE *)(v61 + 303) = 0;
        *(_QWORD *)(v61 + 304) = 0;
        v63 = NtCurrentTeb()->ThreadLocalStoragePointer;
        if ( *(_BYTE *)(v63[TlsIndex] + 8LL) == 0 )
          sub_1455DB994(v63, v62);
        v64 = *v117;
        if ( *v117 == 0 )
          *(_QWORD *)(v61 + 304) = 0;
        *(_QWORD *)(v61 + 312) = 0;
        v65 = NtCurrentTeb()->ThreadLocalStoragePointer;
        v66 = v65[TlsIndex];
        if ( *(_BYTE *)(v66 + 8) == 0 )
        {
          sub_1455DB994(v66, v65);
          v64 = *v117;
        }
        if ( v64 == 0 )
          *(_QWORD *)(v61 + 312) = 0;
        *(_QWORD *)(v61 + 320) = 0;
        v67 = NtCurrentTeb()->ThreadLocalStoragePointer;
        v68 = v67[TlsIndex];
        if ( *(_BYTE *)(v68 + 8) == 0 )
        {
          sub_1455DB994(v68, v67);
          v64 = *v117;
        }
        if ( v64 == 0 )
          *(_QWORD *)(v61 + 320) = 0;
        *(_OWORD *)(v61 + 328) = 0;
        *(_BYTE *)(v61 + 344) &= 0xE0u;
      }
      v69 = v57;
      LOBYTE(v118) = v58;
      LODWORD(v119) = v56;
      LOBYTE(v69) = v57 & 0x7F;
      v120 = v69;
      v70 = _mm_broadcastb_epi8((__m128i)v69);
      while ( 1 )
      {
        v71 = (unsigned int)dword_14AB77BC0;
        v72 = (char *)qword_14AB77BC8;
        if ( dword_14AB77BC0 != 0 )
          break;
        v83 = 0;
LABEL_86:
        v84 = (unsigned int)(2 * v83);
        if ( (unsigned int)v84 < 0x11 )
          v84 = 16;
        v85 = (unsigned __int64)(100 * v84 + 86);
        *(__int128 *)((char *)&v85 - 8) = 0x2F149902F149903uLL;
        *((_QWORD *)&v85 + 1) = (((v85 * (unsigned __int128)0x2F149902F149903uLL) >> 64) - 1)
                              | ((unsigned __int64)(((v85 * (unsigned __int128)0x2F149902F149903uLL) >> 64) - 1) >> 1);
        *((_QWORD *)&v85 + 1) |= (*((_QWORD *)&v85 + 1) >> 2)
                               | ((*((_QWORD *)&v85 + 1) | (*((_QWORD *)&v85 + 1) >> 2)) >> 4);
        v86 = (*((_QWORD *)&v85 + 1)
             | (*((_QWORD *)&v85 + 1) >> 8)
             | ((*((_QWORD *)&v85 + 1) | (*((_QWORD *)&v85 + 1) >> 8)) >> 16))
            + 1LL;
        v87 = 9 * (v86 & 0xFFFFFFFFFFFFFFF0uLL);
        v88 = sub_144D9C140(16, v87);
        v90 = 0;
        qword_14AB77BC8 = v88;
        dword_14AB77BC0 = v86 >> 4;
        do
        {
          *(__m128i *)(v88 + v90) = v6;
          v90 += 144;
        }
        while ( v87 != v90 );
        if ( v71 != 0 )
        {
          v91 = v72;
          v92 = &v72[144 * v71];
          do
          {
            for ( m = 0; m != 16; ++m )
            {
              if ( !__OFSUB__(0, v91[m]) )
              {
                v95 = *(_DWORD *)&v91[8 * m + 16];
                for ( n = (dword_14AB77BC0 - 1) & (v95 >> 7); ; n = (dword_14AB77BC0 - 1) & (unsigned int)(n + 1) )
                {
                  v97 = 144 * n;
                  v98 = _mm_sign_epi8(*(__m128i *)(qword_14AB77BC8 + 144 * n), *(__m128i *)(qword_14AB77BC8 + 144 * n));
                  v99 = _mm_movemask_epi8(v98);
                  if ( v99 != 0 )
                    break;
                }
                v93 = __tzcnt(v99);
                v94 = v97 + qword_14AB77BC8;
                *(_BYTE *)(v94 + v93) = v95 & 0x7F;
                *(_DWORD *)(v94 + 8 * v93 + 16) = *(_DWORD *)&v91[8 * m + 16];
                *(_WORD *)(v94 + 8 * v93 + 20) = *(_WORD *)&v91[8 * m + 20];
                *(_WORD *)(v94 + 8 * v93 + 22) = (unsigned __int8)v91[8 * m + 22];
                v91[m] = 0x80;
              }
            }
            v91 += 144;
          }
          while ( v91 != v92 );
        }
        if ( v72 != nullptr )
          operator delete(v72, m);
      }
      for ( ii = (v57 >> 7) & (dword_14AB77BC0 - 1); ; ii = (dword_14AB77BC0 - 1) & (ii + 1) )
      {
        v74 = 144LL * ii;
        v75 = *(__m128i *)(qword_14AB77BC8 + v74);
        v76 = qword_14AB77BC8 + v74;
        v77 = _mm_cmpeq_epi8(v70, v75);
        v78 = _mm_movemask_epi8(v77);
        if ( v78 != 0 )
        {
          _R9D = (unsigned __int16)v78;
          while ( 1 )
          {
            v80 = __tzcnt(_R9D);
            if ( *(_DWORD *)(v76 + 8 * v80 + 16) == v57 )
              break;
            __asm { blsr    r9d, r9d }
            if ( _ZF )
              goto LABEL_84;
          }
          v100 = 16 * dword_14AB77BC0;
          v101 = (16 * ii) | v80;
          if ( v101 == 16 * dword_14AB77BC0 )
          {
            v102 = v116;
          }
          else
          {
            v102 = v116;
            while ( __OFSUB__(0, *(_BYTE *)((v101 & 0xF) + qword_14AB77BC8 + 144LL * (v101 >> 4))) )
            {
              if ( v100 == ++v101 )
                goto LABEL_105;
            }
            v100 = v101;
          }
          goto LABEL_105;
        }
LABEL_84:
        v81 = _mm_sign_epi8(v75, v75);
        v82 = _mm_movemask_epi8(v81);
        if ( v82 != 0 )
          break;
      }
      v83 = dword_14AB77BC4;
      if ( dword_14AB77BC4 == 1392 * dword_14AB77BC0 / 0x64u )
        goto LABEL_86;
      v109 = __tzcnt(v82);
      v100 = v109 | (16 * ii);
      *(_BYTE *)(v76 + v109) = v120;
      ++dword_14AB77BC4;
      v72 = (char *)qword_14AB77BC8;
      if ( v100 == 16 * dword_14AB77BC0 )
      {
        v102 = v116;
      }
      else
      {
        v102 = v116;
        while ( __OFSUB__(0, *(_BYTE *)((v100 & 0xF) + qword_14AB77BC8 + 144LL * (v100 >> 4))) )
        {
          if ( 16 * dword_14AB77BC0 == ++v100 )
          {
            v100 = 16 * dword_14AB77BC0;
            break;
          }
        }
      }
      v110 = v100 & 0xF;
      v111 = qword_14AB77BC8 + 144LL * (v100 >> 4);
      *(_DWORD *)(v111 + 8 * v110 + 16) = v57;
      *(_DWORD *)(v111 + 8 * v110 + 20) = 0;
LABEL_105:
      v103 = v100;
      v104 = v118;
      v105 = (__int16)v119;
      v106 = v100 & 0xF;
      v107 = &v72[144 * (v103 >> 4)];
      v107[8 * v106 + 22] = v118;
      *(_WORD *)&v107[8 * v106 + 20] = v105;
      v107[8 * v106 + 23] = 0;
      if ( qword_14AB77C30 != nullptr )
      {
        v113 = v105;
        v114 = v104;
        v115 = 0;
        qword_14AB77C30(&unk_14AB77BE0, v57, &v113);
      }
      v48 = v122;
      jj = v102;
      if ( v49 != v102 )
      {
        for ( jj = v49 + 1; ; ++jj )
        {
          if ( jj >= v102 )
          {
            if ( jj == v102 )
            {
              jj = v102;
              break;
            }
          }
          else if ( !__OFSUB__(0, v122[80 * (jj >> 4) + (jj & 0xF)]) )
          {
            break;
          }
        }
      }
      v49 = jj;
      v53 = 80LL * (jj >> 4) + 4LL * (jj & 0xF) + 16;
    }
    while ( v53 != v121 );
  }
  return sub_141A17D40(&v124);
}
