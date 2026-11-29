<?php

declare(strict_types=1);

namespace example\overlay;

use mammoth\event\input\KeyPressEvent;
use mammoth\event\Listener;
use mammoth\event\render\RenderEvent;
use mammoth\imgui\Col;
use mammoth\imgui\Cond;
use mammoth\imgui\ImGui;
use mammoth\imgui\TableFlags;
use mammoth\imgui\WindowFlags;
use mammoth\input\Key;
use mammoth\plugin\PluginBase;

class Main extends PluginBase implements Listener {

    private bool $open = false;
    private bool $hud = true;
    private float $speed = 1.0;
    private int $mode = 0;
    private string $name = 'Steve';
    /** @var array{float, float, float} */
    private array $color = [0.4, 0.7, 1.0];
    private int $clicks = 0;

    protected function onEnable(): void {
        $this->getGame()->getPluginManager()->registerEvents($this, $this);
    }

    public function onPress(KeyPressEvent $event): void {
        if ($event->getKey() !== Key::F8) {
            return;
        }
        $this->open = !$this->open;
        // the mouse has to leave the camera to click in the window
        $this->open ? $this->getGame()->releaseCursor() : $this->getGame()->grabCursor();
        $event->cancel();
    }

    public function onRender(RenderEvent $event): void {
        if ($this->hud) {
            $this->drawHud();
        }
        if ($this->open) {
            $this->drawWindow();
        }
    }

    private function drawHud(): void {
        $color = ImGui::ColorConvertFloat4ToU32([...$this->color, 1.0]);
        $draw = ImGui::GetForegroundDrawList();
        $text = sprintf('Mammoth  %.0f fps', ImGui::GetFramerate());
        $draw->AddRectFilled([8, 8], [16 + ImGui::CalcTextSize($text)[0], 30], ImGui::Col32(0, 0, 0, 140), 4.0);
        $draw->AddText([12, 11], $color, $text);
    }

    private function drawWindow(): void {
        ImGui::SetNextWindowSize([420, 380], Cond::FirstUseEver);
        if (ImGui::Begin('Mammoth overlay', $this->open, WindowFlags::NoCollapse)) {
            ImGui::SeparatorText('Widgets');
            ImGui::Checkbox('Show the HUD', $this->hud);
            ImGui::SliderFloat('Speed', $this->speed, 0.0, 10.0);
            ImGui::Combo('Mode', $this->mode, ['Survival', 'Creative', 'Spectator']);
            ImGui::InputText('Name', $this->name);
            ImGui::ColorEdit3('HUD color', $this->color);
            if (ImGui::Button('Click me')) {
                $this->clicks++;
            }
            ImGui::SameLine();
            ImGui::Text("clicked {$this->clicks} times");
            ImGui::ProgressBar(fmod(ImGui::GetTime(), 3.0) / 3.0);

            ImGui::SeparatorText('Table');
            if (ImGui::BeginTable('plugins', 2, TableFlags::Borders | TableFlags::RowBg)) {
                ImGui::TableSetupColumn('Plugin');
                ImGui::TableSetupColumn('Version');
                ImGui::TableHeadersRow();
                foreach ($this->getGame()->getPluginManager()->getPlugins() as $plugin) {
                    ImGui::TableNextRow();
                    ImGui::TableNextColumn();
                    ImGui::Text($plugin->getName());
                    ImGui::TableNextColumn();
                    ImGui::TextColored([0.6, 0.9, 0.6, 1.0], $plugin->getDescription()->getVersion());
                }
                ImGui::EndTable();
            }
            ImGui::PushStyleColor(Col::Text, ImGui::Col32(255, 200, 0));
            ImGui::TextWrapped("Hello {$this->name}, this window is drawn by PHP.");
            ImGui::PopStyleColor();
        }
        ImGui::End();
        if (!$this->open) {
            $this->getGame()->grabCursor();
        }
    }
}
