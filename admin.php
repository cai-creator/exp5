<?php
$db_path = '/mnt/e/study/计算机网络/作业/exp5/licenses.db';
$db = new PDO('sqlite:' . $db_path);
$db->exec("CREATE TABLE IF NOT EXISTS licenses (seq TEXT PRIMARY KEY, max_users INT, admin_user TEXT, create_time INT)");

session_start();
if(!isset($_SESSION['admin']) && $_POST['action'] == 'login') {
    $user = $_POST['username'];
    $pass = $_POST['password'];
    if($user == 'admin' && $pass == 'your_admin_pass') {
        $_SESSION['admin'] = $user;
    } else {
        die("用户名或密码错误");
    }
}
if(!isset($_SESSION['admin'])) {
    echo '<form method="post">
        用户名：<input type="text" name="username"><br>
        密码：<input type="password" name="password"><br>
        <input type="hidden" name="action" value="login">
        <button type="submit">登录</button>
    </form>';
    exit;
}

if($_POST['action'] == 'gen_seq') {
    do {
        $seq = str_pad(random_int(0, 9999999999), 10, '0', STR_PAD_LEFT);
        $stmt = $db->prepare("SELECT seq FROM licenses WHERE seq = ?");
        $stmt->execute([$seq]);
    } while($stmt->fetch());

    $max_users = $_POST['user_count'];
    $admin = $_SESSION['admin'];
    $stmt = $db->prepare("INSERT INTO licenses VALUES (?, ?, ?, ?)");
    $stmt->execute([$seq, $max_users, $admin, time()]);

    echo "<div style='color:green'>生成成功！</div>";
    echo "生成的序列号为：<strong>{$seq}</strong><br>";
    echo "对应最大并发用户数：{$max_users}";
} else {
    echo '<form method="post">
        选择许可证类型：
        <select name="user_count">
            <option value="10">10人许可证</option>
            <option value="50">50人许可证</option>
            <option value="100">100人许可证</option>
        </select><br>
        <input type="hidden" name="action" value="gen_seq">
        <button type="submit">生成序列号</button>
    </form>';
}
?>
