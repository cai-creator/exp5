
# Socket许可证认证系统

基于UDP Socket实现的带并发用户限制的许可证认证系统。

## 系统架构

- 管理员Web界面：使用PHP + SQLite管理许可证
- 许可证服务器：C++语言实现的UDP服务器，管理许可证状态
- 客户端：C++语言实现的许可证验证客户端

## 环境准备

### 依赖安装（Ubuntu）

```bash
sudo apt update
sudo apt install g++ php apache2 php-sqlite3 libsqlite3-dev
```

## 编译

```bash
# 编译辅助函数
g++ -c dgram.cpp -o dgram.o

# 编译服务器
g++ lserv.cpp dgram.o -o lserv -lsqlite3 -lpthread

# 编译客户端
g++ lclnt.cpp dgram.o -o lclnt -lpthread
```

## 部署

### 1. 部署Web管理界面

将 `admin.php` 复制到Apache Web根目录：

```bash
sudo cp admin.php /var/www/html/
sudo chown www-data:www-data /var/www/html/admin.php
```

### 2. 生成许可证

访问 `http://localhost/admin.php`，使用以下凭据登录：
- 用户名：`admin`
- 密码：`your_admin_pass`

选择许可证类型并生成序列号。

### 3. 启动许可证服务器

```bash
./lserv &
```

服务器默认监听端口2020。

### 4. 运行客户端

```bash
./lclnt
```

首次运行时输入生成的序列号。

## 测试方案

### 基础功能测试

1. 生成一个3用户的测试许可证
2. 启动3个客户端，观察是否都能正常运行
3. 启动第4个客户端，观察是否提示 "no tickets available"
4. 正常关闭其中一个客户端，再启动新的客户端，观察是否可以正常获取许可证

### 客户端崩溃测试

1. 启动一个客户端
2. 使用 `kill -9 &lt;PID&gt;` 强制杀死客户端
3. 等待1分钟，观察服务器日志
4. 启动新的客户端，观察是否可以正常获取许可证

### 服务器崩溃恢复测试

1. 启动服务器和2个客户端
2. 强制杀死服务器
3. 重启服务器
4. 观察旧客户端是否自动恢复状态
5. 启动新的客户端，观察是否可以正常获取剩余名额

## 注意事项

- 数据库文件 `licenses.db` 需要可写权限
- 确保防火墙允许2020端口通信
- 跨主机测试时需要修改客户端中的服务器地址
