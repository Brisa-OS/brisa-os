-- corsix-toque.lua (20/12/2026): gancho de TESTE do toque no CorsixTH (só na cópia de teste em /tmp/corsix-lua,
-- nunca no pacote). Anexado ao fim do Lua/app.lua da cópia. Com BRISA_TOQUE=1: abre o nível 1 sozinho e a cada
-- 250 ms escreve no stdout
--   "EST t=<ms> zoom=<z> esq=<0|1> obj=<0|1> staff=<0|1> objs=<n>"
-- (esq = botão esquerdo apertado para o jogo; obj = janela de pôr objeto aberta; objs = objetos no hospital).
-- Comandos por arquivo (/tmp/corsix-cmd, lido e apagado a cada tick): "planta" abre a colocação de uma planta.
if os.getenv("BRISA_TOQUE") then
  local SDLt = require("sdl")
  local ini_orig = App.init
  function App:init(...)
    local r = ini_orig(self, ...)
    self:loadLevel(1, "full")
    return r
  end
  local tick_orig = App.onTick
  local ultimo = 0
  function App:onTick(...)
    local r = tick_orig(self, ...)
    if not self.world or not self.ui then return r end
    local agora = SDLt.getTicks()
    local f = io.open("/tmp/corsix-cmd", "r")
    if f then
      local c = f:read("*l") or ""
      f:close(); os.remove("/tmp/corsix-cmd")
      if c == "planta" and self.objects.plant then
        self.ui:addWindow(UIPlaceObjects(self.ui, {{object = self.objects.plant, qty = 1}}, false))
      end
    end
    if agora - ultimo >= 250 then
      ultimo = agora
      local n = 0
      for _ in pairs(self.world.objects or {}) do n = n + 1 end
      print(string.format("EST t=%d zoom=%.3f esq=%d obj=%d staff=%d objs=%d", agora, self.ui.zoom_factor or -1,
        self.ui.buttons_down.mouse_left and 1 or 0, self.ui:getWindow(UIPlaceObjects) and 1 or 0,
        self.ui:getWindow(UIPlaceStaff) and 1 or 0, n))
      io.stdout:flush()
    end
    return r
  end
end
