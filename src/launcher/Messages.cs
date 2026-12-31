using System;

internal static class Messages {
    static readonly string[,] translations={
        {"Параметр Spore имеет","Unrecognized Spore configuration format."},
        {"Не найден параметр Spore","A Spore registry entry is missing."},
        {"После настройки путь","A path changed after setup. It was left alone."},
        {"Для изменения путей","Windows permission is required for path changes."},
        {"Нет исходных","No earlier registry values were recorded."},
        {"Не удалось открыть настройки","Could not access the Spore settings."},
        {"Настройки изменились","Windows settings changed during setup."},
        {"Не удалось сохранить прежние","Could not preserve earlier settings."},
        {"Не удалось проверить результат","Could not verify the new settings."},
        {"Сначала выйди","Close Spore and ModAPI Launcher first."},
        {"Путь должен","Paths must remain on C."},
        {"Неверное имя папки","Invalid folder name."},
        {"Перенаправленная","A file or folder points elsewhere. Launch stopped."},
        {"Запись вне","Cannot write outside Continuum."},
        {"Этот экземпляр","Launch from the SporeContinuum folder in the Steam installation on C."},
        {"Нужна 64","64-bit Windows required."},
        {"Не найден файл игры ","Missing game file "},
        {"Steam обновил","The Galactic Adventures version changed. Compatibility needs to be checked."},
        {"Изменился компонент ","Changed component "},
        {"В папке запуска найден лишний компонент ","Unexpected component "},
        {"Отсутствует компонент","Spore requires DirectX 9."},
        {"Нужен Microsoft","Microsoft Visual C++ Redistributable x86 required."},
        {"Открой Steam","Open Steam and sign in to a Galactic Adventures account, then play again."},
        {"Steam не подтвердил","Check the Galactic Adventures installation (24720) in Steam."},
        {"Сеанс Continuum","Continuum is already in use. Wait until the game closes."},
        {"Перезапусти Continuum","Run Continuum as a standard user."},
        {"Проверка путей","The Spore paths could not be verified."},
        {"Windows не подтвердила","Windows did not apply the new paths."},
        {"Сохранения изменились","Saves changed during copy."},
        {"Запусти Spore","Start as a standard user. Windows will ask for setup permission separately."},
        {"Папки обычной","Original Spore profile unavailable."},
        {"Неизвестный профиль","Unrecognized Spore profile."},
        {"Слишком глубокая","Too many nested folders."},
        {"Недостаточно места","Not enough space on C to create a backup."},
        {"Копия сохранения","Damaged backup. Your current saves were left untouched."},
        {"Файлы изменились","Files changed during backup. Close the game and retry."},
        {"Нельзя восстановить","This folder cannot be restored."},
        {"Не удалось проверить сохранение","Could not verify the restored data."}
    };
    internal static string For(Exception exception,bool en){
        string text=exception.Message;
        int split=text.IndexOf(" / ",StringComparison.Ordinal);
        if(split>0 && text[0]>=0x0400 && text[0]<0x0500)
            return en?text.Substring(split+3):text.Substring(0,split);
        if(en)for(int i=0;i<translations.GetLength(0);i++){
            string key=translations[i,0];
            if(text.StartsWith(key,StringComparison.Ordinal))
                return translations[i,1]+(key.EndsWith(" ")?text.Substring(key.Length):"");
        }
        return text;
    }
}
