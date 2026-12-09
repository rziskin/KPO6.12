import argparse
import contextlib
import http.client as http_client
import json
import os
from pathlib import Path
import socket
import subprocess
import tempfile
import time
import uuid
from urllib.parse import quote

ROOT = Path(__file__).resolve().parents[1]


def free_ports(count):
    with contextlib.ExitStack() as stack:
        sockets = [stack.enter_context(socket.socket()) for _ in range(count)]
        for connection in sockets:
            connection.bind(('127.0.0.1', 0))
        return [connection.getsockname()[1] for connection in sockets]


def http(port, method, path, body=None, headers=None):
    connection = http_client.HTTPConnection('127.0.0.1', port, timeout=25)
    try:
        connection.request(method, path, body=body, headers=headers or {})
        response = connection.getresponse()
        return response.status, response.read(), dict(response.getheaders())
    finally:
        connection.close()


def json_http(port, method, path, body=None, headers=None):
    status, content, _ = http(port, method, path, body, headers)
    return status, json.loads(content)


def multipart(fields, content, filename='sample.cpp'):
    boundary = 'vyshbuild-' + uuid.uuid4().hex
    chunks = []
    for name, value in fields.items():
        chunks.append(f'--{boundary}\r\nContent-Disposition: form-data; name="{name}"\r\n\r\n{value}\r\n'.encode())
    chunks.append(f'--{boundary}\r\nContent-Disposition: form-data; name="file"; filename="{filename}"\r\nContent-Type: application/octet-stream\r\n\r\n'.encode())
    chunks.extend([content, f'\r\n--{boundary}--\r\n'.encode()])
    return b''.join(chunks), {'Content-Type': 'multipart/form-data; boundary=' + boundary}


class Processes:
    def __init__(self, binary_dir, data_root):
        self.binary_dir = binary_dir
        self.data_root = data_root
        self.ports = dict(zip(['store', 'analysis', 'gateway'], free_ports(3)))
        self.children = {}
        self.logs = []

    def start(self, service):
        """Запускает один сервис с собственным окружением и ждёт готовности его HTTP-порта."""
        environment = os.environ.copy()
        environment.update({
            'HOST': '127.0.0.1', 'PORT': str(self.ports[service]),
            'DATA_DIR': str(self.data_root / service),
            'STORE_URL': f'http://127.0.0.1:{self.ports["store"]}',
            'ANALYSIS_URL': f'http://127.0.0.1:{self.ports["analysis"]}',
        })
        log = open(self.data_root / f'{service}.log', 'ab')
        self.logs.append(log)
        process = subprocess.Popen([str(self.binary_dir / f'{service}_service')], cwd=ROOT,
                                   env=environment, stdout=log, stderr=subprocess.STDOUT)
        self.children[service] = process
        deadline = time.monotonic() + 10
        while time.monotonic() < deadline:
            if process.poll() is not None:
                raise AssertionError(f'{service} exited with {process.returncode}')
            try:
                if json_http(self.ports[service], 'GET', '/health')[0] == 200:
                    return
            except (OSError, http_client.HTTPException):
                pass
            time.sleep(0.05)
        raise AssertionError(f'{service} did not start')

    def stop(self, service):
        process = self.children.pop(service, None)
        if process is not None:
            process.terminate()
            try:
                process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.kill()
                process.wait(timeout=5)

    def close(self):
        for service in list(self.children):
            self.stop(service)
        for log in self.logs:
            log.close()


def verify(binary_dir):
    with tempfile.TemporaryDirectory(prefix='vyshbuild-http-') as directory:
        data_root = Path(directory)
        processes = Processes(binary_dir, data_root)
        try:
            for service in ['store', 'analysis', 'gateway']:
                processes.start(service)
            gateway = processes.ports['gateway']
            analysis = processes.ports['analysis']
            content = b'int main() { return 0; }\r\n'
            body, headers = multipart({'student_id': 'Иван "Тест"', 'assignment_id': 'dz3'}, content)
            status, result = json_http(gateway, 'POST', '/submissions', body, headers)
            assert status == 201 and result['report']['passed'] is True, (status, result)
            first = result['submission']
            assert result['report']['rule'] == 'cpp_main'
            assert first['status'] == 'completed' and first['student_id'] == 'Иван "Тест"'
            assert http(gateway, 'GET', '/artifacts/' + first['artifact_id'])[:2] == (200, content)
            assert json_http(gateway, 'GET', '/submissions/' + first['id'] + '/report')[1] == result['report']
            status, repeated = json_http(gateway, 'POST', '/submissions', body, headers)
            assert status == 201 and repeated['submission']['id'] != first['id']
            empty_body, empty_headers = multipart({'student_id': 'student-2', 'assignment_id': 'dz3'}, b'', 'empty.txt')
            status, empty = json_http(gateway, 'POST', '/submissions', empty_body, empty_headers)
            assert status == 201 and empty['report']['passed'] is False
            assert empty['submission']['status'] == 'completed'
            no_main_body, no_main_headers = multipart({'student_id': 'student-2', 'assignment_id': 'without-main'}, b'int helper() { return 0; }')
            status, no_main = json_http(gateway, 'POST', '/submissions', no_main_body, no_main_headers)
            assert status == 201 and no_main['report']['passed'] is False
            assert no_main['submission']['status'] == 'completed' and no_main['report']['rule'] == 'cpp_main'
            assert json_http(gateway, 'POST', '/submissions')[0] == 400
            assert json_http(gateway, 'GET', '/submissions/not-an-id')[0] == 400
            assert json_http(gateway, 'GET', '/submissions/' + uuid.uuid4().hex)[0] == 404
            assert json_http(gateway, 'GET', '/assignments/%FF/reports')[0] == 400
            unicode_assignment = 'дз 4'
            unicode_body, unicode_headers = multipart({'student_id': 'student-3', 'assignment_id': unicode_assignment}, b'int main() {}')
            assert json_http(gateway, 'POST', '/submissions', unicode_body, unicode_headers)[0] == 201
            status, unicode_summary = json_http(gateway, 'GET', '/assignments/' + quote(unicode_assignment, safe='') + '/reports')
            assert status == 200 and unicode_summary['summary']['total'] == 1
            assert json_http(analysis, 'POST', '/analyze', b'{bad json', {'Content-Type': 'application/json'})[0] == 400
            request = {key: first[key] for key in ['student_id', 'assignment_id', 'artifact_id']}
            request['submission_id'] = first['id']
            status, cached = json_http(analysis, 'POST', '/analyze', json.dumps(request).encode(), {'Content-Type': 'application/json'})
            assert status == 200 and cached == result['report']
            status, summary = json_http(gateway, 'GET', '/assignments/dz3/reports')
            assert status == 200 and summary['summary'] == {'total': 3, 'passed': 2, 'failed': 1, 'processing': 0, 'errors': 0}
            assert json_http(gateway, 'GET', '/')[0] == 404
            processes.stop('analysis')
            status, failure = json_http(gateway, 'POST', '/submissions', body, headers)
            assert status == 503 and failure['service'] == 'analysis' and failure['state_saved'] is True
            saved = json_http(gateway, 'GET', '/submissions/' + failure['submission_id'])[1]
            assert saved['status'] == 'failed' and saved['artifact_id']
            assert http(gateway, 'GET', '/artifacts/' + saved['artifact_id'])[:2] == (200, content)
            assert json_http(gateway, 'GET', '/assignments/dz3/reports')[0] == 503
            assert len(json_http(gateway, 'GET', '/assignments/dz3/submissions')[1]['submissions']) == 4
            processes.start('analysis')
            processes.stop('store')
            status, failure = json_http(gateway, 'POST', '/submissions', body, headers)
            assert status == 503 and failure['service'] == 'store'
            saved = json_http(gateway, 'GET', '/submissions/' + failure['submission_id'])[1]
            assert saved['status'] == 'failed' and saved['artifact_id'] is None
            processes.start('store')
            for service in ['gateway', 'analysis', 'store']:
                processes.stop(service)
            for service in ['store', 'analysis', 'gateway']:
                processes.start(service)
            assert http(gateway, 'GET', '/artifacts/' + first['artifact_id'])[:2] == (200, content)
            assert json_http(gateway, 'GET', '/submissions/' + first['id'] + '/report')[1] == result['report']
            status, summary = json_http(gateway, 'GET', '/assignments/dz3/reports')
            assert status == 200 and summary['summary'] == {'total': 5, 'passed': 2, 'failed': 1, 'processing': 0, 'errors': 2}
            (data_root / 'analysis' / (first['id'] + '.record')).unlink()
            assert json_http(gateway, 'GET', '/submissions/' + first['id'] + '/report')[0] == 502
            assert json_http(gateway, 'GET', '/assignments/dz3/reports')[0] == 502
            print('PASS HTTP integration: upload, download, empty file, history, errors, service failures, restart')
        except BaseException:
            for log in processes.logs:
                log.flush()
            for path in data_root.glob('*.log'):
                print(f'\n{path.name}:\n{path.read_text(errors="replace")[-4000:]}')
            raise
        finally:
            processes.close()


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--bin-dir', type=Path, required=True)
    arguments = parser.parse_args()
    verify(arguments.bin_dir.resolve())


if __name__ == '__main__':
    main()
