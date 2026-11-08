#!/bin/bash

# build spine static library
mkdir -p obj
clang -c libs/onig/src/ascii.c -Ilibs/onig/include -Ilibs/onig/src -o obj/ascii.o
clang -c libs/onig/src/big5.c -Ilibs/onig/include -Ilibs/onig/src -o obj/big5.o
clang -c libs/onig/src/cp1251.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/cp1251.o
clang -c libs/onig/src/euc_jp.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/euc_jp.o
clang -c libs/onig/src/euc_jp_prop.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/euc_jp_prop.o
clang -c libs/onig/src/euc_kr.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/euc_kr.o
clang -c libs/onig/src/euc_tw.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/euc_tw.o
clang -c libs/onig/src/gb18030.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/gb18030.o
clang -c libs/onig/src/iso8859_1.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_1.o
clang -c libs/onig/src/iso8859_10.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_10.o
clang -c libs/onig/src/iso8859_11.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_11.o
clang -c libs/onig/src/iso8859_13.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_13.o
clang -c libs/onig/src/iso8859_14.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_14.o
clang -c libs/onig/src/iso8859_15.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_15.o
clang -c libs/onig/src/iso8859_16.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_16.o
clang -c libs/onig/src/iso8859_2.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_2.o
clang -c libs/onig/src/iso8859_3.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_3.o
clang -c libs/onig/src/iso8859_4.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_4.o
clang -c libs/onig/src/iso8859_5.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_5.o
clang -c libs/onig/src/iso8859_6.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_6.o
clang -c libs/onig/src/iso8859_7.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_7.o
clang -c libs/onig/src/iso8859_8.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_8.o
clang -c libs/onig/src/iso8859_9.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/iso8859_9.o
clang -c libs/onig/src/koi8.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/koi8.o
clang -c libs/onig/src/koi8_r.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/koi8_r.o
clang -c libs/onig/src/mktable.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/mktable.o
clang -c libs/onig/src/onig_init.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/onig_init.o
clang -c libs/onig/src/regcomp.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regcomp.o
clang -c libs/onig/src/regenc.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regenc.o
clang -c libs/onig/src/regerror.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regerror.o
clang -c libs/onig/src/regexec.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regexec.o
clang -c libs/onig/src/regext.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regext.o
clang -c libs/onig/src/reggnu.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/reggnu.o
clang -c libs/onig/src/regparse.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regparse.o
clang -c libs/onig/src/regposerr.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regposerr.o
clang -c libs/onig/src/regposix.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regposix.o
clang -c libs/onig/src/regsyntax.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regsyntax.o
clang -c libs/onig/src/regtrav.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regtrav.o
clang -c libs/onig/src/regversion.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/regversion.o
clang -c libs/onig/src/sjis.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/sjis.o
clang -c libs/onig/src/sjis_prop.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/sjis_prop.o
clang -c libs/onig/src/st.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/st.o
clang -c libs/onig/src/unicode.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/unicode.o
clang -c libs/onig/src/unicode_fold1_key.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/unicode_fold1_key.o
clang -c libs/onig/src/unicode_fold2_key.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/unicode_fold2_key.o
clang -c libs/onig/src/unicode_fold3_key.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/unicode_fold3_key.o
clang -c libs/onig/src/unicode_fold_data.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/unicode_fold_data.o
clang -c libs/onig/src/unicode_unfold_key.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/unicode_unfold_key.o
clang -c libs/onig/src/utf16_be.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/utf16_be.o
clang -c libs/onig/src/utf16_le.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/utf16_le.o
clang -c libs/onig/src/utf32_be.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/utf32_be.o
clang -c libs/onig/src/utf32_le.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/utf32_le.o
clang -c libs/onig/src/utf8.c -Ilibs/onig/include  -Ilibs/onig/src -o obj/utf8.o

ar rc obj/libonig.a obj/ascii.o obj/big5.o obj/onig_init.o obj/regcomp.o obj/regenc.o obj/regerror.o obj/regexec.o obj/regext.o obj/reggnu.o obj/regparse.o obj/regposerr.o obj/regposix.o obj/regsyntax.o obj/regtrav.o obj/regversion.o obj/sjis.o obj/sjis_prop.o obj/st.o obj/unicode.o obj/unicode_fold1_key.o obj/unicode_fold2_key.o obj/unicode_fold3_key.o obj/unicode_fold_data.o obj/unicode_unfold_key.o obj/utf16_be.o obj/utf16_le.o obj/utf32_be.o obj/utf32_le.o obj/utf8.o
