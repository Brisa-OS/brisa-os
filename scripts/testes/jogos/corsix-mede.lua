-- corsix-mede.lua (20/12/2026): gancho de MEDIÇÃO do CorsixTH para o teste do zoom (só na cópia de teste em /tmp,
-- nunca no pacote). Anexado ao fim do Lua/app.lua da cópia. Variáveis de ambiente:
--   BRISA_MEDE_ZOOMS="1 0.75 0.6 0.5"   zooms a medir, BRISA_MEDE_SEG=20 segundos por zoom, BRISA_MEDE_POVOA=60 s em
--   velocidade máxima antes (para encher o mapa de gente). Abre o nível 1 sozinho e escreve no stdout:
--   "MEDE zoom=Z ticks_s=N" (ticks do jogo por segundo = quadros; o mundo anda 1 passo por tick: < 15 = jogo lento)
if os.getenv("BRISA_MEDE_ZOOMS") then
  local zooms = {}
  for z in os.getenv("BRISA_MEDE_ZOOMS"):gmatch("%S+") do zooms[#zooms + 1] = tonumber(z) end
  local seg = tonumber(os.getenv("BRISA_MEDE_SEG") or "20")
  local povoa = tonumber(os.getenv("BRISA_MEDE_POVOA") or "60")
  local SDLm = require("sdl")
  local ini_orig = App.init
  function App:init(...)
    local r = ini_orig(self, ...)
    self:loadLevel(1, "full")
    return r
  end
  local tick_orig = App.onTick
  local fase, t_fase, n, i, outro = "povoa", nil, 0, 0, 0
  function App:onTick(...)
    local r = tick_orig(self, ...)
    if not self.world then return r end
    local agora = SDLm.getTicks()
    if not t_fase then
      t_fase = agora; self.world:setSpeed("Max speed"); print("MEDE povoando " .. povoa .. " s"); io.stdout:flush()
    end
    n = n + 1
    if fase == "povoa" then
      if agora - t_fase >= povoa * 1000 then
        self.world:setSpeed("Normal"); fase = "mede"; i = 1; self.ui:setZoom(zooms[1]); t_fase = agora; n = 0
      end
    elseif math.abs((self.ui.zoom_factor or 1) - zooms[i]) > 0.01 then
      outro = (outro or 0) + 1; self.ui:setZoom(zooms[i])   -- algo mudou o zoom: volta e conta
    end
    if fase == "mede" and agora - t_fase >= seg * 1000 then
      print(string.format("MEDE zoom=%.2f ticks_s=%.1f aplicado=%.2f reaplicado=%d", zooms[i], n * 1000 / (agora - t_fase), self.ui.zoom_factor or -1, outro or 0)); outro = 0
      io.stdout:flush()
      i = i + 1
      if i > #zooms then print("MEDE fim"); io.stdout:flush(); os.exit(0) end
      self.ui:setZoom(zooms[i]); t_fase = agora; n = 0
    end
    return r
  end
end
