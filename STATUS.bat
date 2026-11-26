@echo off
rem STATUS.bat - abre o app "Background work" no navegador: o que roda em segundo plano neste PC (mattes, cortes, cozinha, filas),
rem quanto falta e a que horas acaba. So le: nunca inicia, para ou muda nenhum trabalho.
rem O app fica em tools\status-app (server.py + index.html); a pagina e http://127.0.0.1:8737/
rem Sem janela: o leitor roda escondido (pythonw) e abre a pagina; clicar de novo so abre a pagina outra vez.
cd /d "%~dp0"
start "" pythonw -I tools\status-app\server.py --open
