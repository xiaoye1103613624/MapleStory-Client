-- 2026-12-10 登录配置服务端下发：game_config 初始化脚本
-- 执行端：live 服务端 BeiDou-Server_s9 所用数据库（beidou）
-- 执行人：用户自行执行（AI 未获写库授权）
--
-- 说明：
--   config_type='login'  config_sub_type='Client'（与现有 server/Client 口径一致）
--   config_clazz：URL 用 java.lang.String；商城开关用 java.lang.Boolean
--   GameConfig.get("login", <code>, <default>) 读取；未配置行时回退客户端内置常量。
--   URL 值与客户端原内置常量一致（Configuration.h:327-330），可按需改成你的实际站点。
--   商城开关默认 false=原生商城；改为 true 则主菜单"商城"入口打开窗口内商城。

INSERT INTO game_config (config_type, config_sub_type, config_clazz, config_code, config_value, config_desc)
VALUES
  ('login', 'Client', 'java.lang.String',  'joinlink',  'https://www.nexon.com/account/en/create',
   '登录页"注册账号"按钮跳转URL（CLIENT_CONFIG 0x37A0）'),
  ('login', 'Client', 'java.lang.String',  'website',   'http://maplestory.nexon.net/',
   '登录页"官网"按钮跳转URL（CLIENT_CONFIG 0x37A0）'),
  ('login', 'Client', 'java.lang.String',  'findid',    'https://www.nexon.com/account/en/login',
   '登录页"找回ID"按钮跳转URL（CLIENT_CONFIG 0x37A0）'),
  ('login', 'Client', 'java.lang.String',  'findpass',  'https://www.nexon.com/account/en/reset-password',
   '登录页"找回密码"按钮跳转URL（CLIENT_CONFIG 0x37A0）'),
  ('login', 'Client', 'java.lang.Boolean', 'cashshop_window_mode', 'false',
   '窗口内商城开关：true=窗口内商城 / false=原生商城（CLIENT_CONFIG 0x37A0）');

-- 复核：执行后应看到 5 行
-- SELECT config_type, config_sub_type, config_code, config_value FROM game_config WHERE config_type='login';
--
-- 幂等提示：若重复执行，请先删旧行再 INSERT（表 config_code 无唯一索引）：
-- DELETE FROM game_config WHERE config_type='login' AND config_code IN
--   ('joinlink','website','findid','findpass','cashshop_window_mode');
--
-- 生效：GameConfig 单例在服务端启动时全量加载；运行中改动可用管理端 ConfigService.update
--       （GameConfig.update 即时刷新内存），或重启服务端。
