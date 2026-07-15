@echo off
echo Testando problema de drift do ESP...
echo.
echo Opcoes:
echo 1. Usar codigo atual (tenta matriz nativa + fallback)
echo 2. Usar apenas matriz calculada (mais estavel)
echo 3. Desabilitar suavizacao completamente
echo 4. Testar com diferentes fatores de suavizacao
echo.
echo Para testar opcao 2 (recomendado se matriz nativa estiver falhando):
echo 1. Copie camera_fix_alternativo.cpp para src\core\camera.cpp
echo 2. Recompile o projeto
echo.
echo Se ainda tiver drift com opcao 2:
echo - Verifique os calculos de WorldToScreen em math.hpp
echo - Teste com lerp_factor = 1.0 (sem suavizacao)
echo - Verifique se o FOV esta correto
echo.
pause