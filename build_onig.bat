@echo off

REM build onig static library
if not exist obj mkdir obj

REM Using cl.exe (MSVC). Replace with clang-cl if using Clang for Windows
cl /c /nologo /Zi /Od /DONIG_STATIC libs\onig\src\ascii.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\ascii.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\big5.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\big5.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\cp1251.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\cp1251.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\euc_jp.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\euc_jp.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\euc_jp_prop.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\euc_jp_prop.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\euc_kr.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\euc_kr.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\euc_tw.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\euc_tw.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\gb18030.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\gb18030.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_1.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_1.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_10.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_10.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_11.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_11.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_13.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_13.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_14.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_14.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_15.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_15.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_16.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_16.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_2.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_2.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_3.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_3.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_4.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_4.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_5.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_5.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_6.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_6.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_7.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_7.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_8.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_8.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\iso8859_9.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\iso8859_9.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\koi8.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\koi8.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\koi8_r.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\koi8_r.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\mktable.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\mktable.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\onig_init.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\onig_init.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regcomp.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regcomp.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regenc.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regenc.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regerror.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regerror.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regexec.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regexec.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regext.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regext.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\reggnu.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\reggnu.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regparse.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regparse.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regposerr.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regposerr.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regposix.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regposix.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regsyntax.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regsyntax.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regtrav.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regtrav.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\regversion.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\regversion.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\sjis.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\sjis.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\sjis_prop.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\sjis_prop.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\st.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\st.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\unicode.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\unicode.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\unicode_fold1_key.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\unicode_fold1_key.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\unicode_fold2_key.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\unicode_fold2_key.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\unicode_fold3_key.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\unicode_fold3_key.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\unicode_fold_data.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\unicode_fold_data.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\unicode_unfold_key.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\unicode_unfold_key.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\utf16_be.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\utf16_be.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\utf16_le.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\utf16_le.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\utf32_be.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\utf32_be.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\utf32_le.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\utf32_le.obj
cl /c /nologo /DONIG_STATIC libs\onig\src\utf8.c /Ilibs\onig\include /Ilibs\onig\src /Foobj\utf8.obj

REM Create static library
lib /out:obj\libonig.lib obj\ascii.obj obj\big5.obj obj\onig_init.obj obj\regcomp.obj obj\regenc.obj obj\regerror.obj obj\regexec.obj obj\regext.obj obj\reggnu.obj obj\regparse.obj obj\regposerr.obj obj\regposix.obj obj\regsyntax.obj obj\regtrav.obj obj\regversion.obj obj\sjis.obj obj\sjis_prop.obj obj\st.obj obj\unicode.obj obj\unicode_fold1_key.obj obj\unicode_fold2_key.obj obj\unicode_fold3_key.obj obj\unicode_fold_data.obj obj\unicode_unfold_key.obj obj\utf16_be.obj obj\utf16_le.obj obj\utf32_be.obj obj\utf32_le.obj obj\utf8.obj
