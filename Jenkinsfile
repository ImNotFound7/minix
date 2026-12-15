// MiniX pipeline: push to main -> test -> build -> push images to Docker Hub -> bump tags in Git.
// Argo CD sees the tag bump and deploys. Jenkins never talks to the cluster.
pipeline {
    agent any
    options {
        disableConcurrentBuilds()
        timestamps()
        buildDiscarder(logRotator(numToKeepStr: '30'))
    }
    environment {
        REGISTRY  = 'docker.io/imnotfound'
        PLATFORMS = 'linux/amd64,linux/arm64'
        VALUES    = 'deploy/helm/minix/values.yaml'
    }
    stages {
        // Jenkins' own tag-bump commit triggers the webhook too; don't build it again.
        // The newest bump ("deploy: images <sha7>-<build>") names the commit it built. Skip only if
        // EVERY commit after that one is minix-ci's (or says [skip ci], e.g. a config-only demo
        // change Argo CD deploys by itself): a bump can land on top of a teammate's merge, and that
        // merge must still be built. Not based on the last *successful* build, so a failure after
        // the bump can't start a build loop.
        stage('Skip bot commit') {
            steps {
                script {
                    env.SKIP = sh(returnStdout: true, script: '''
                        built=$(git log -1 --author='^minix-ci' --format=%s HEAD | sed -n 's/^deploy: images \\([0-9a-f]\\{7\\}\\)-.*/\\1/p')
                        if [ -z "$built" ] || ! git merge-base --is-ancestor "$built" HEAD 2>/dev/null; then echo false; exit; fi
                        total=$(git rev-list --count "$built..HEAD")
                        humans=$(git log --format='%an|%s' "$built..HEAD" | grep -v -e '^minix-ci|' -e '\\[skip ci\\]' | grep -c . || true)
                        if [ "$total" -gt 0 ] && [ "$humans" -eq 0 ]; then echo true; else echo false; fi
                    ''').trim()
                    env.TAG = "${env.GIT_COMMIT.take(7)}-${env.BUILD_NUMBER}"
                    if (env.SKIP == 'true') {
                        currentBuild.result = 'NOT_BUILT'
                        currentBuild.description = 'only minix-ci / [skip ci] commits, skipped'
                    } else {
                        currentBuild.description = "tag ${env.TAG}"
                    }
                }
            }
        }
        stage('Engine tests') {
            when { environment name: 'SKIP', value: 'false' }
            steps {
                sh './scripts/engine-build.sh'
            }
            post {
                always { junit allowEmptyResults: true, testResults: 'app/engine/build/test-results/engine-tests.xml' }
            }
        }
        stage('Gateway tests') {
            when { environment name: 'SKIP', value: 'false' }
            steps {
                sh '''
                    rm -rf app/gateway/build/test-results
                    docker build --target test-results --output type=local,dest=app/gateway/build/test-results app/gateway
                    test "$(cat app/gateway/build/test-results/exit-code)" = 0
                '''
            }
            post {
                always { junit allowEmptyResults: true, testResults: 'app/gateway/build/test-results/*.xml' }
            }
        }
        stage('Docker Hub login') {
            when { environment name: 'SKIP', value: 'false' }
            steps {
                withCredentials([usernamePassword(credentialsId: 'dockerhub', usernameVariable: 'DH_USER', passwordVariable: 'DH_TOKEN')]) {
                    sh 'echo "$DH_TOKEN" | docker login -u "$DH_USER" --password-stdin'
                }
            }
        }
        stage('Images') {
            when { environment name: 'SKIP', value: 'false' }
            steps {
                sh 'docker buildx build --platform "$PLATFORMS" --target runtime -t "$REGISTRY/minix-engine:$TAG" --push app/engine'
                sh 'docker buildx build --platform "$PLATFORMS" --target runtime -t "$REGISTRY/minix-gateway:$TAG" --push app/gateway'
                sh 'docker buildx build --platform "$PLATFORMS" --build-arg VERSION="$TAG" -t "$REGISTRY/minix-web:$TAG" --push app/web-ui'
                sh 'docker buildx build --platform "$PLATFORMS" -t "$REGISTRY/minix-replay-runner:$TAG" --push app/replay'
            }
        }
        stage('Bump image tags') {
            when { environment name: 'SKIP', value: 'false' }
            steps {
                withCredentials([usernamePassword(credentialsId: 'github-token', usernameVariable: 'GH_USER', passwordVariable: 'GH_TOKEN')]) {
                    sh '''
                        set -e
                        for attempt in 1 2 3; do
                            git fetch -q origin main
                            git checkout -q -B ci-bump origin/main
                            for c in engine gateway web replay; do
                                sed -i "/^$c:/,/^[a-z]/ s|^    tag: .*|    tag: \\"$TAG\\"|" "$VALUES"
                            done
                            git diff --quiet && { echo "tags already at $TAG"; exit 0; }
                            git -c user.name=minix-ci -c user.email=minix-ci@users.noreply.github.com \
                                commit -q -am "deploy: images $TAG"
                            if git -c credential.helper= \
                                   -c credential.helper='!f(){ echo username=$GH_USER; echo password=$GH_TOKEN; }; f' \
                                   push -q origin HEAD:main; then
                                exit 0
                            fi
                            echo "main moved, retrying ($attempt)"
                        done
                        exit 1
                    '''
                }
            }
        }
    }
    post {
        always { sh 'docker logout >/dev/null 2>&1 || true' }
        // Skipped bot builds are NOT_BUILT, so they send no mail.
        // A mail problem (SMTP down, plugin missing) must never change the build result.
        success { script { try {
            emailext to: '$DEFAULT_RECIPIENTS', mimeType: 'text/plain',
                subject: "MiniX build #${env.BUILD_NUMBER} SUCCESS (${env.TAG})",
                body: """Build #${env.BUILD_NUMBER} passed and pushed its images.

Commit: ${env.GIT_COMMIT}
Tests:  \${TEST_COUNTS, var="pass"} passed, \${TEST_COUNTS, var="fail"} failed
Images: ${env.REGISTRY}/minix-{engine,gateway,web,replay-runner}:${env.TAG}
Argo CD deploys the new tags within about 30 s.

Console: ${env.BUILD_URL}console
"""
        } catch (Throwable e) { echo "build mail not sent: ${e}" } } }
        failure { script { try {
            emailext to: '$DEFAULT_RECIPIENTS', mimeType: 'text/plain',
                subject: "MiniX build #${env.BUILD_NUMBER} FAILED",
                body: """Build #${env.BUILD_NUMBER} failed. Nothing was deployed: the image tags in Git were not changed.
Images may have reached Docker Hub if a stage after the push failed; they are not used.

Commit: ${env.GIT_COMMIT}

Failed tests:
\${FAILED_TESTS, showStack=false, showMessage=true}

Last 60 log lines:
\${BUILD_LOG, maxLines=60}

Console: ${env.BUILD_URL}console
"""
        } catch (Throwable e) { echo "build mail not sent: ${e}" } } }
    }
}
